/*
 * lws-limits - lws with short time limits, for port/tests/check-limits.py.
 *
 *   lws-limits server PORT ORIGIN [CERT KEY]
 *       files from ORIGIN; /post reads a body; /stat answers "live=N ws=M
 *       free=K sndbuf=B" (connections lws holds, WebSockets among them, free KiB,
 *       SO_SNDBUF of this connection); /quit. WebSocket:
 *       "flood" sends 16 KiB messages without end, "sink" only receives.
 *       At most 120 descriptors.
 *   lws-limits client ADDRESS PORT
 *       one WebSocket connection after another to /1, /2 ... /6, each ended by
 *       the other side's misbehaviour; prints how and after how long.
 * Limits: 5 s for each step (or LWS_LIMIT), ping after 3 s of silence, hang up after 8 s.
 * LWS_SNDBUF=CONNECTIONS,BYTES calls lws_aros_set_send_buffer().
 */
#include <libwebsockets.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#ifdef __AROS__
#include <proto/exec.h>
#include <proto/bsdsocket.h>
#include <lws_aros.h>
#define FREE_K() ((long)(AvailMem(MEMF_ANY) / 1024))
#else
#define FREE_K() 0L
#endif

static int quit, live, ws, over, up;
static size_t got;
static char why[80];

struct pss { char kind; };

static int
sndbuf(struct lws *wsi)
{
	int size = 0;
	socklen_t len = sizeof size;

	getsockopt(lws_get_socket_fd(wsi), SOL_SOCKET, SO_SNDBUF, (void *)&size, &len);
	return size;
}

static int
answer(struct lws *wsi, const char *text)
{
	uint8_t buf[LWS_PRE + 512], *start = buf + LWS_PRE, *p = start, *end = buf + sizeof buf - 1;
	size_t n = strlen(text);

	if (lws_add_http_common_headers(wsi, HTTP_STATUS_OK, "text/plain", n, &p, end) ||
	    lws_finalize_write_http_header(wsi, start, &p, end))
		return -1;
	memcpy(start, text, n);
	if (lws_write(wsi, start, n, LWS_WRITE_HTTP_FINAL) != (int)n)
		return -1;
	return lws_http_transaction_completed(wsi) ? -1 : 0;
}

static int
cb(struct lws *wsi, enum lws_callback_reasons reason, void *user, void *in, size_t len)
{
	static uint8_t block[LWS_PRE + 16384];
	struct pss *p = user;
	char text[64];

	switch (reason) {
	case LWS_CALLBACK_WSI_CREATE:
		live++;
		break;
	case LWS_CALLBACK_WSI_DESTROY:
		live--;
		break;
	case LWS_CALLBACK_HTTP:
		p->kind = *lws_get_protocol(wsi)->name;
		if (p->kind == 'q')
			quit = 1;
		if (p->kind == 'p')
			return 0;
		if (p->kind == 's' || p->kind == 'q') {
			lws_snprintf(text, sizeof text, "live=%d ws=%d free=%ld sndbuf=%d\n", live, ws, FREE_K(), sndbuf(wsi));
			return answer(wsi, text);
		}
		break;
	case LWS_CALLBACK_HTTP_BODY_COMPLETION:
		return answer(wsi, "posted\n");
	case LWS_CALLBACK_CLOSED:
		ws--;
		return 0;
	case LWS_CALLBACK_ESTABLISHED:
		ws++;
		if (!strcmp(lws_get_protocol(wsi)->name, "flood"))
			lws_callback_on_writable(wsi);
		return 0;
	case LWS_CALLBACK_SERVER_WRITEABLE:
		if (lws_write(wsi, block + LWS_PRE, 16384, LWS_WRITE_BINARY) < 16384)
			return -1;
		lws_callback_on_writable(wsi);
		return 0;
	case LWS_CALLBACK_CLIENT_ESTABLISHED:
		up = 1;
		return 0;
	case LWS_CALLBACK_CLIENT_RECEIVE:
		got += len;
		return 0;
	case LWS_CALLBACK_CLIENT_CONNECTION_ERROR:
		lws_snprintf(why, sizeof why, "error: %s", in ? (char *)in : "?");
		over++;
		return 0;
	case LWS_CALLBACK_CLIENT_CLOSED:
		lws_snprintf(why, sizeof why, "closed");
		over++;
		return 0;
	default:
		break;
	}
	return lws_callback_http_dummy(wsi, reason, user, in, len);
}

static const struct lws_protocols protocols[] = {
	{ "http", cb, sizeof(struct pss), 0, 0, NULL, 0 },
	{ "post", cb, sizeof(struct pss), 0, 0, NULL, 0 },
	{ "stat", cb, sizeof(struct pss), 0, 0, NULL, 0 },
	{ "quit", cb, sizeof(struct pss), 0, 0, NULL, 0 },
	{ "flood", cb, sizeof(struct pss), 0, 0, NULL, 0 },
	{ "sink", cb, sizeof(struct pss), 0, 0, NULL, 0 },
	LWS_PROTOCOL_LIST_TERM
};

static void
tick(lws_sorted_usec_list_t *sul)
{
	(void)sul;	/* only wakes lws_service() */
}

int
main(int argc, const char **argv)
{
	static const struct lws_protocol_vhost_options any = {
		NULL, NULL, "*", "application/octet-stream" };
	static const lws_retry_bo_t idle = {
		.secs_since_valid_ping = 3, .secs_since_valid_hangup = 8 };
	static struct lws_http_mount m[4];
	static const char *const point[] = { "/", "/post", "/stat", "/quit" };
	struct lws_context_creation_info info;
	struct lws_client_connect_info ci;
	lws_sorted_usec_list_t sul;
	struct lws_context *cx;
	lws_usec_t t, until;
	char path[8];
	int n, bad = 0;

	if (argc < 4)
		return 2;
	lws_set_log_level(LLL_ERR, NULL);
	memset(&info, 0, sizeof info);
	memset(&sul, 0, sizeof sul);
	info.protocols = protocols;
	n = getenv("LWS_LIMIT") ? atoi(getenv("LWS_LIMIT")) : 5;
	info.timeout_secs = info.connect_timeout_secs = info.timeout_secs_ah_idle = (unsigned int)n;
	info.keepalive_timeout = 5;
	info.retry_and_idle_policy = &idle;
#if defined(__AROS__)
	if (getenv("LWS_SNDBUF")) {
		unsigned int conns, bytes;

		if (sscanf(getenv("LWS_SNDBUF"), "%u,%u", &conns, &bytes) == 2)
			lws_aros_set_send_buffer(conns, bytes);
	}
#endif
	if (!strcmp(argv[1], "server")) {
		for (n = 0; n < 4; n++) {
			m[n].mount_next = n < 3 ? &m[n + 1] : NULL;
			m[n].mountpoint = point[n];
			m[n].mountpoint_len = (unsigned char)strlen(point[n]);
			m[n].origin = m[n].protocol = protocols[n].name;
			m[n].origin_protocol = LWSMPRO_CALLBACK;
		}
		m[0].origin = argv[3];
		m[0].protocol = NULL;
		m[0].def = "index.html";
		m[0].origin_protocol = LWSMPRO_FILE;
		m[0].extra_mimetypes = &any;
		info.mounts = m;
		info.port = atoi(argv[2]);
		info.fd_limit_per_thread = 120;
#if defined(LWS_WITH_TLS)
		if (argc > 5) {
			info.options = LWS_SERVER_OPTION_DO_SSL_GLOBAL_INIT;
			info.ssl_cert_filepath = argv[4];
			info.ssl_private_key_filepath = argv[5];
		}
#endif
		if (!(cx = lws_create_context(&info)))
			return 1;
		until = lws_now_usecs() + 400 * LWS_US_PER_SEC;
		while (!quit && lws_now_usecs() < until && lws_service(cx, 0) >= 0)
			;
		lws_context_destroy(cx);
		/* what lws holds for itself (listening, waking) is only counted
		 * when it goes, so the balance is -2 when all are gone */
		printf("result=%s live=%d\n", quit && live == -2 ? "ok" : "fail", live);
		return !quit || live != -2;
	}

	info.port = CONTEXT_PORT_NO_LISTEN;
	if (!(cx = lws_create_context(&info)))
		return 1;
	for (n = 1; n <= 6; n++) {
		memset(&ci, 0, sizeof ci);
		lws_snprintf(path, sizeof path, "/%d", n);
		ci.context = cx;
		ci.host = ci.origin = ci.address = argv[2];
		ci.port = atoi(argv[3]);
		ci.path = path;
		ci.protocol = ci.local_protocol_name = "sink";
		up = 0;
		over = 0;
		got = 0;
		t = lws_now_usecs();
		lws_client_connect_via_info(&ci);
		while (!over && lws_now_usecs() < t + 25 * LWS_US_PER_SEC) {
			lws_sul_schedule(cx, 0, &sul, tick, LWS_US_PER_SEC);
			if (lws_service(cx, 0) < 0)
				break;
		}
		printf("case=%d up=%d got=%lu ended=%d ms=%ld %s\n", n, up, (unsigned long)got, over,
		       (long)((lws_now_usecs() - t) / 1000), over ? why : "");
		bad += over != 1;
	}
	lws_sul_cancel(&sul);
	lws_context_destroy(cx);
	printf("result=%s\n", bad ? "fail" : "ok");
	return !!bad;
}
