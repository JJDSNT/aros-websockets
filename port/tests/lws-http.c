/*
 * lws-http PORT ORIGIN [CERT KEY] - http(s) server for port/tests/check-http.py:
 *   /            files from ORIGIN
 *   /post        reads a body, answers "len=N fnv=HASH"
 *   /sse         50 server-sent events, one each 10 ms
 *   /quit        stops the server (also after 100 s)
 * Prints the system memory in use at the start and end.
 */
#include <libwebsockets.h>
#include <proto/exec.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define EVENTS 50

static int quit, sse_open, sse_gone;

struct pss {
	unsigned long	len;
	uint32_t	fnv;
	int		event;
	lws_sorted_usec_list_t sul;
	struct lws	*wsi;
	char		sse, reply;
};

static void
tick(lws_sorted_usec_list_t *sul)
{
	struct pss *p = lws_container_of(sul, struct pss, sul);

	lws_callback_on_writable(p->wsi);
}

static int
headers(struct lws *wsi, const char *type, lws_filepos_t len)
{
	uint8_t buf[LWS_PRE + 1024], *start = buf + LWS_PRE, *p = start,
		*end = buf + sizeof(buf) - 1;

	return lws_add_http_common_headers(wsi, HTTP_STATUS_OK, type, len, &p, end) ||
	       lws_finalize_write_http_header(wsi, start, &p, end);
}

static int
cb_post(struct lws *wsi, enum lws_callback_reasons reason, void *user, void *in, size_t len)
{
	struct pss *p = user;
	uint8_t buf[LWS_PRE + 64];
	size_t n;
	int m;

	switch (reason) {
	case LWS_CALLBACK_HTTP:
		p->len = 0;
		p->fnv = 2166136261u;
		return 0;
	case LWS_CALLBACK_HTTP_BODY:
		p->len += (unsigned long)len;
		for (n = 0; n < len; n++)
			p->fnv = (p->fnv ^ ((uint8_t *)in)[n]) * 16777619u;
		return 0;
	case LWS_CALLBACK_HTTP_BODY_COMPLETION:
		m = lws_snprintf((char *)buf + LWS_PRE, 64, "len=%lu fnv=%08x\n",
				 p->len, (unsigned int)p->fnv);
		if (headers(wsi, "text/plain", (lws_filepos_t)m))
			return -1;
		p->reply = 1;
		lws_callback_on_writable(wsi);
		return 0;
	case LWS_CALLBACK_HTTP_WRITEABLE:
		if (!p || !p->reply)
			break;
		p->reply = 0;
		m = lws_snprintf((char *)buf + LWS_PRE, 64, "len=%lu fnv=%08x\n",
				 p->len, (unsigned int)p->fnv);
		if (lws_write(wsi, buf + LWS_PRE, (size_t)m, LWS_WRITE_HTTP_FINAL) != m)
			return -1;
		return lws_http_transaction_completed(wsi) ? -1 : 0;
	default:
		break;
	}
	return lws_callback_http_dummy(wsi, reason, user, in, len);
}

static int
cb_sse(struct lws *wsi, enum lws_callback_reasons reason, void *user, void *in, size_t len)
{
	struct pss *p = user;
	uint8_t buf[LWS_PRE + 64];
	int m;

	switch (reason) {
	case LWS_CALLBACK_HTTP:
		p->sse = 1;
		p->event = 0;
		p->wsi = wsi;
		sse_open++;
		if (headers(wsi, "text/event-stream", LWS_ILLEGAL_HTTP_CONTENT_LEN))
			return -1;
		lws_http_mark_sse(wsi);
		lws_callback_on_writable(wsi);
		return 0;
	case LWS_CALLBACK_HTTP_WRITEABLE:
		if (!p || !p->sse)
			break;
		m = lws_snprintf((char *)buf + LWS_PRE, 64, "id: %d\ndata: event %d\n\n",
				 p->event, p->event);
		p->event++;
		if (lws_write(wsi, buf + LWS_PRE, (size_t)m, p->event == EVENTS ?
			      LWS_WRITE_HTTP_FINAL : LWS_WRITE_HTTP) != m)
			return -1;
		if (p->event == EVENTS)
			return lws_http_transaction_completed(wsi) ? -1 : 0;
		lws_sul_schedule(lws_get_context(wsi), 0, &p->sul, tick, 10 * LWS_US_PER_MS);
		return 0;
	case LWS_CALLBACK_CLOSED_HTTP:
		if (p && p->sse) {
			if (p->event < EVENTS)
				sse_gone++;
			p->sse = 0;
			lws_sul_cancel(&p->sul);
		}
		break;
	default:
		break;
	}
	return lws_callback_http_dummy(wsi, reason, user, in, len);
}

static int
cb_quit(struct lws *wsi, enum lws_callback_reasons reason, void *user, void *in, size_t len)
{
	if (reason == LWS_CALLBACK_HTTP)
		quit = 1;
	return lws_callback_http_dummy(wsi, reason, user, in, len);
}

static const struct lws_protocols protocols[] = {
	{ "http", lws_callback_http_dummy, 0, 0, 0, NULL, 0 },
	{ "post", cb_post, sizeof(struct pss), 0, 0, NULL, 0 },
	{ "sse", cb_sse, sizeof(struct pss), 0, 0, NULL, 0 },
	{ "quit", cb_quit, 0, 0, 0, NULL, 0 },
	LWS_PROTOCOL_LIST_TERM
};

static void
mount(struct lws_http_mount *m, const struct lws_http_mount *next, const char *point,
      const char *name)
{
	memset(m, 0, sizeof *m);
	m->mount_next = next;
	m->mountpoint = point;
	m->mountpoint_len = (unsigned char)strlen(point);
	m->origin = m->protocol = name;
	m->origin_protocol = LWSMPRO_CALLBACK;
}

int
main(int argc, const char **argv)
{
	static const struct lws_protocol_vhost_options any = {
		NULL, NULL, "*", "application/octet-stream" };
	struct lws_context_creation_info info;
	struct lws_http_mount files, post, sse, stop;
	struct lws_context *cx;
	lws_usec_t until;
	size_t before = AvailMem(MEMF_ANY);

	if (argc < 3)
		return 2;
	lws_set_log_level(LLL_ERR | LLL_WARN, NULL);
	mount(&stop, NULL, "/quit", "quit");
	mount(&sse, &stop, "/sse", "sse");
	mount(&post, &sse, "/post", "post");
	mount(&files, &post, "/", NULL);
	files.origin = argv[2];
	files.protocol = NULL;
	files.def = "index.html";
	files.origin_protocol = LWSMPRO_FILE;
	files.extra_mimetypes = &any;

	memset(&info, 0, sizeof info);
	info.port = atoi(argv[1]);
	info.protocols = protocols;
	info.mounts = &files;
	if (argc > 4) {
		info.options = LWS_SERVER_OPTION_DO_SSL_GLOBAL_INIT;
		info.ssl_cert_filepath = argv[3];
		info.ssl_private_key_filepath = argv[4];
	}
	cx = lws_create_context(&info);
	if (!cx)
		return 1;
	until = lws_now_usecs() + 100 * LWS_US_PER_SEC;
	while (!quit && lws_now_usecs() < until && lws_service(cx, 0) >= 0)
		;
	lws_context_destroy(cx);
	printf("quit=%d sse_open=%d sse_gone=%d memory_kept=%ldK\n", quit, sse_open,
	       sse_gone, ((long)before - (long)AvailMem(MEMF_ANY)) / 1024);
	return !quit;
}
