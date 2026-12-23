/*
 * lws-echo - WebSocket echo end for the Autobahn conformance suite
 * (port/tests/run-autobahn.sh), with permessage-deflate.
 *
 *   lws-echo server PORT
 *       echo until an http request comes, 15 min at most
 *   lws-echo client HOST ADDRESS PORT AGENT
 *       ask the fuzzing server how many cases it has, echo each of them, then
 *       ask it for the report
 *
 * LWS_ECHO_PING=S: ping a connection S seconds after it last proved valid
 * (lws' own default is 40 s here), for port/tests/pmd-stress.py.
 */
#include <libwebsockets.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

struct msg {
	struct msg	*next;
	size_t		len, pos;
	int		binary, sent;
	/* LWS_PRE + len bytes follow */
};
#define PAYLOAD(m) ((unsigned char *)(m + 1) + LWS_PRE)

struct pss {
	unsigned char	*rx;
	size_t		rxlen, rxmax;
	struct msg	*out;
	int		queued, paused;
};

static int quit, counting, cases, closed;

static int
receive(struct lws *wsi, struct pss *p, void *in, size_t len)
{
	struct msg *m, **t;

	if (p->rxlen + len > p->rxmax) {
		size_t max = (p->rxlen + len) * 2;
		unsigned char *n = realloc(p->rx, max);

		if (!n)
			return -1;
		p->rx = n;
		p->rxmax = max;
	}
	if (len)
		memcpy(p->rx + p->rxlen, in, len);
	p->rxlen += len;
	if (!lws_is_final_fragment(wsi))
		return 0;

	m = malloc(sizeof *m + LWS_PRE + p->rxlen);
	if (!m)
		return -1;
	m->next = NULL;
	m->len = p->rxlen;
	m->binary = lws_frame_is_binary(wsi);
	m->sent = 0;
	m->pos = 0;
	if (p->rxlen)
		memcpy(PAYLOAD(m), p->rx, p->rxlen);
	p->rxlen = 0;
	for (t = &p->out; *t; t = &(*t)->next)
		;
	*t = m;
	if (++p->queued > 8 && !p->paused) {
		p->paused = 1;
		lws_rx_flow_control(wsi, 0);
	}
	lws_callback_on_writable(wsi);
	return 0;
}

static int
writeable(struct lws *wsi, struct pss *p)
{
	struct msg *m = p->out;
	size_t n;
	int first;

	/* with deflate the buffer may be read until the next writeable: only
	 * then can the message go */
	if (m && m->sent) {
		p->out = m->next;
		free(m);
		m = p->out;
		p->queued--;
	}
	if (p->paused && p->queued < 4) {
		p->paused = 0;
		lws_rx_flow_control(wsi, 1);
	}
	if (!m)
		return 0;
	/* in fragments: lws holds 2 MB at most of what the socket did not take */
	n = m->len - m->pos;
	if (n > 65536)
		n = 65536;
	first = !m->pos;
	m->pos += n;
	m->sent = m->pos == m->len;
	/* the LWS_PRE bytes before a later fragment are payload already sent */
	if (lws_write(wsi, PAYLOAD(m) + m->pos - n, n, lws_write_ws_flags(m->binary ?
		      LWS_WRITE_BINARY : LWS_WRITE_TEXT, first, m->sent)) < (int)n)
		return -1;
	lws_callback_on_writable(wsi);
	return 0;
}

static int
cb(struct lws *wsi, enum lws_callback_reasons reason, void *user, void *in, size_t len)
{
	struct pss *p = user;
	struct msg *m;
	char num[16];

	switch (reason) {
	case LWS_CALLBACK_HTTP:
		quit = 1;
		return -1;
	case LWS_CALLBACK_CLIENT_CONNECTION_ERROR:
		printf("connection error: %s\n", in ? (char *)in : "?");
		closed = 1;
		break;
	case LWS_CALLBACK_CLIENT_RECEIVE:
		if (counting) {
			lws_strnncpy(num, (char *)in, len, sizeof num);
			cases = atoi(num);
			break;
		}
		return receive(wsi, p, in, len);
	case LWS_CALLBACK_RECEIVE:
		return receive(wsi, p, in, len);
	case LWS_CALLBACK_CLIENT_WRITEABLE:
	case LWS_CALLBACK_SERVER_WRITEABLE:
		return writeable(wsi, p);
	case LWS_CALLBACK_CLIENT_CLOSED:
	case LWS_CALLBACK_CLOSED:
		closed = 1;
		free(p->rx);
		p->rx = NULL;
		while ((m = p->out)) {
			p->out = m->next;
			free(m);
		}
		break;
	default:
		break;
	}
	return 0;
}

static const struct lws_protocols protocols[] = {
	{ "echo", cb, sizeof(struct pss), 0, 0, NULL, 0 },
	LWS_PROTOCOL_LIST_TERM
};

static const struct lws_extension server_ext[] = {
	{ "permessage-deflate", lws_extension_callback_pm_deflate, "permessage-deflate" },
	{ NULL, NULL, NULL }
}, client_ext[] = {
	{ "permessage-deflate", lws_extension_callback_pm_deflate,
	  "permessage-deflate; client_no_context_takeover; client_max_window_bits" },
	{ NULL, NULL, NULL }
};

static int
request(struct lws_context *cx, const char **argv, const char *path)
{
	struct lws_client_connect_info ci;
	lws_usec_t until = lws_now_usecs() + 120 * LWS_US_PER_SEC;

	memset(&ci, 0, sizeof ci);
	ci.context = cx;
	ci.host = ci.origin = argv[2];
	ci.address = argv[3];
	ci.port = atoi(argv[4]);
	ci.path = path;
	ci.local_protocol_name = "echo";
	closed = 0;
	if (!lws_client_connect_via_info(&ci))
		return -1;
	while (!closed && lws_now_usecs() < until)
		if (lws_service(cx, 0) < 0)
			return -1;
	return closed ? 0 : -1;
}

int
main(int argc, const char **argv)
{
	struct lws_context_creation_info info;
	static lws_retry_bo_t idle;
	struct lws_context *cx;
	lws_usec_t until;
	char path[128];
	int n, bad = 0;

	if (argc < 3)
		return 2;
	lws_set_log_level(LLL_ERR, NULL);
	memset(&info, 0, sizeof info);
	info.protocols = protocols;
	info.pt_serv_buf_size = 32 * 1024;
	if (getenv("LWS_ECHO_PING")) {
		idle.secs_since_valid_ping = (uint16_t)atoi(getenv("LWS_ECHO_PING"));
		idle.secs_since_valid_hangup = (uint16_t)(idle.secs_since_valid_ping + 30);
		info.retry_and_idle_policy = &idle;
	}
	info.options = LWS_SERVER_OPTION_VALIDATE_UTF8;

	if (!strcmp(argv[1], "server")) {
		info.port = atoi(argv[2]);
		info.extensions = server_ext;
		if (!(cx = lws_create_context(&info)))
			return 1;
		until = lws_now_usecs() + 900 * LWS_US_PER_SEC;
		while (!quit && lws_now_usecs() < until && lws_service(cx, 0) >= 0)
			;
		lws_context_destroy(cx);
		printf("result=%s role=server\n", quit ? "ok" : "fail");
		return !quit;
	}
	if (argc < 6)
		return 2;
	info.port = CONTEXT_PORT_NO_LISTEN;
	info.extensions = client_ext;
	if (!(cx = lws_create_context(&info)))
		return 1;
	counting = 1;
	for (n = 0; n < 60 && !cases; n++)	/* the suite may still be starting */
		if (request(cx, argv, "/getCaseCount") || !cases)
			usleep(500000);
	counting = 0;
	for (n = 1; n <= cases; n++) {
		lws_snprintf(path, sizeof path, "/runCase?case=%d&agent=%s", n, argv[5]);
		bad += !!request(cx, argv, path);
	}
	lws_snprintf(path, sizeof path, "/updateReports?agent=%s", argv[5]);
	bad += !!request(cx, argv, path);
	lws_context_destroy(cx);
	printf("result=%s role=client cases=%d unfinished=%d\n",
	       cases && !bad ? "ok" : "fail", cases, bad);
	return !cases || bad;
}
