/*
 * lws-get HOST ADDRESS PORT PATH [ca=FILE] [h1] [n=COUNT] [put=SIZE] [stay]
 *         [timeout=S]
 * HTTP client for port/tests/run-http-client.sh. ca: https, verified against
 * FILE for HOST. h1: do not offer h2. n: that many requests at once, sharing
 * a connection where the server allows. put: send SIZE patterned bytes.
 * stay: do not follow redirects. One line per request, then a summary:
 *   request=I status=S len=L fnv=H end=complete|closed|error|deadline [why]
 * lws sets no limit of its own once a response has begun: the program's own
 * deadline (timeout=S, 30 s) does.
 */
#include <libwebsockets.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#if defined(__AROS__)
#include <proto/exec.h>
#define FREE_MEM() ((long)AvailMem(MEMF_ANY))
#else
#define FREE_MEM() 0L
#endif

#define MAX 32

struct req {
	unsigned long	len, sent;
	uint32_t	fnv;
	int		status, over;
};

static struct req reqs[MAX];
static int over, count = 1;
static unsigned long put;
static lws_sorted_usec_list_t deadline;

static void
wake(lws_sorted_usec_list_t *sul)
{
}

static void
end(struct lws *wsi, const char *how, const char *why)
{
	struct req *r = lws_get_opaque_user_data(wsi);

	if (!r || r->over)
		return;
	r->over = 1;
	over++;
	printf("request=%d status=%d len=%lu fnv=%08x end=%s %s\n",
	       (int)(r - reqs), r->status, r->len, (unsigned int)r->fnv, how, why);
}

static int
cb(struct lws *wsi, enum lws_callback_reasons reason, void *user, void *in, size_t len)
{
	struct req *r = lws_get_opaque_user_data(wsi);
	char buf[LWS_PRE + 4096], *p = buf + LWS_PRE;
	int n = (int)sizeof buf - LWS_PRE, k;
	uint8_t **h;

	switch (reason) {
	case LWS_CALLBACK_CLIENT_CONNECTION_ERROR:
		end(wsi, "error", in ? (char *)in : "");
		return 0;
	case LWS_CALLBACK_CLOSED_CLIENT_HTTP:
		end(wsi, "closed", "");
		return 0;
	case LWS_CALLBACK_ESTABLISHED_CLIENT_HTTP:
		r->status = (int)lws_http_client_http_response(wsi);
		return 0;
	case LWS_CALLBACK_RECEIVE_CLIENT_HTTP:
		return lws_http_client_read(wsi, &p, &n) < 0 ? -1 : 0;
	case LWS_CALLBACK_RECEIVE_CLIENT_HTTP_READ:
		r->len += (unsigned long)len;
		for (k = 0; k < (int)len; k++)
			r->fnv = (r->fnv ^ ((uint8_t *)in)[k]) * 16777619u;
		return 0;
	case LWS_CALLBACK_COMPLETED_CLIENT_HTTP:
		end(wsi, "complete", "");
		return 0;
	case LWS_CALLBACK_CLIENT_APPEND_HANDSHAKE_HEADER:
		if (!put)
			return 0;
		h = (uint8_t **)in;
		k = lws_snprintf(buf, 32, "%lu", put);
		if (lws_add_http_header_by_token(wsi, WSI_TOKEN_HTTP_CONTENT_LENGTH,
						 (uint8_t *)buf, k, h, *h + len))
			return -1;
		lws_client_http_body_pending(wsi, 1);
		lws_callback_on_writable(wsi);
		return 0;
	case LWS_CALLBACK_CLIENT_HTTP_WRITEABLE:
		if (!put || r->sent == put)
			return 0;
		if ((unsigned long)n > put - r->sent)
			n = (int)(put - r->sent);
		for (k = 0; k < n; k++)
			p[k] = (char)((r->sent + (unsigned long)k) * 7 % 251);
		r->sent += (unsigned long)n;
		if (r->sent == put)
			lws_client_http_body_pending(wsi, 0);
		if (lws_write(wsi, (uint8_t *)p, (size_t)n, r->sent == put ?
			      LWS_WRITE_HTTP_FINAL : LWS_WRITE_HTTP) != n)
			return -1;
		if (r->sent != put)
			lws_callback_on_writable(wsi);
		return 0;
	default:
		return lws_callback_http_dummy(wsi, reason, user, in, len);
	}
}

static const struct lws_protocols protocols[] = {
	{ "http", cb, 0, 0, 0, NULL, 0 },
	LWS_PROTOCOL_LIST_TERM
};

int
main(int argc, const char **argv)
{
	struct lws_context_creation_info info;
	struct lws_client_connect_info ci;
	struct lws_context *cx;
	lws_usec_t start, until;
	long before = FREE_MEM(), used;
	int i, h1 = 0, stay = 0, limit = 30;
	const char *ca = NULL;

	if (argc < 5)
		return 2;
	for (i = 5; i < argc; i++) {
		if (!strncmp(argv[i], "ca=", 3)) ca = argv[i] + 3;
		else if (!strcmp(argv[i], "h1")) h1 = 1;
		else if (!strcmp(argv[i], "stay")) stay = 1;
		else if (!strncmp(argv[i], "n=", 2)) count = atoi(argv[i] + 2);
		else if (!strncmp(argv[i], "put=", 4)) put = strtoul(argv[i] + 4, NULL, 10);
		else if (!strncmp(argv[i], "timeout=", 8)) limit = atoi(argv[i] + 8);
		else return 2;
	}
	if (count < 1 || count > MAX)
		return 2;
	lws_set_log_level(LLL_ERR | LLL_WARN, NULL);
	memset(&info, 0, sizeof info);
	info.port = CONTEXT_PORT_NO_LISTEN;
	info.protocols = protocols;
	info.timeout_secs = info.connect_timeout_secs = 8;
	if (ca) {
		info.options = LWS_SERVER_OPTION_DO_SSL_GLOBAL_INIT;
		info.client_ssl_ca_filepath = ca;
	}
	if (!(cx = lws_create_context(&info)))
		return 1;
	start = lws_now_usecs();
	for (i = 0; i < count; i++) {
		reqs[i].fnv = 2166136261u;
		memset(&ci, 0, sizeof ci);
		ci.context = cx;
		ci.host = ci.origin = argv[1];
		ci.address = argv[2];
		ci.port = atoi(argv[3]);
		ci.path = argv[4];
		ci.method = put ? "PUT" : "GET";
		ci.protocol = "http";
		ci.opaque_user_data = &reqs[i];
		ci.alpn = h1 || !ca ? "http/1.1" : "h2,http/1.1";
		ci.ssl_connection = (ca ? LCCSCF_USE_SSL : 0) |
			(stay ? LCCSCF_HTTP_NO_FOLLOW_REDIRECT : 0) |
			(count > 1 ? LCCSCF_PIPELINE : 0);
		lws_client_connect_via_info(&ci);
	}
	until = start + limit * LWS_US_PER_SEC;
	/* or lws_service() may sleep past it */
	lws_sul_schedule(cx, 0, &deadline, wake, limit * LWS_US_PER_SEC);
	while (over < count && lws_now_usecs() < until && lws_service(cx, 0) >= 0)
		;
	used = (long)(lws_now_usecs() - start) / 1000;
	for (i = 0; i < count; i++)
		if (!reqs[i].over) {
			printf("request=%d status=%d len=%lu fnv=%08x end=deadline\n", i,
			       reqs[i].status, reqs[i].len, (unsigned int)reqs[i].fnv);
			reqs[i].over = 1;
		}
	lws_context_destroy(cx);
	printf("over=%d of=%d ms=%ld memory_kept=%ldK\n", over, count, used,
	       (before - FREE_MEM()) / 1024);
	return over != count;
}
