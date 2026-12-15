/*
 * lws-loopback - self-contained libwebsockets runtime check.
 *
 * One context, one service thread: a ws server vhost on 127.0.0.1:<port>
 * echoes binary messages, a ws client on the same context sends <count>
 * patterned messages of <size> bytes, one in flight, and checks every echo.
 * Prints one result line and exits 0 only if every echo matched.
 *
 * usage: lws-loopback [port] [count] [size] [loglevel]
 */
#include <libwebsockets.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int port = 7681, count = 100, size = 1024;
static int sent, matched, failed, done, established;
static unsigned char *msg;
static struct lws_context *context;

static void
emit_stdout(int level, const char *line)
{
	(void)level;
	fputs(line, stdout);
	fflush(stdout);
}

struct srv_pss {
	unsigned char	*buf;
	size_t		len;
	int		pending;
};

/* client-side reassembly of the current echo */
static unsigned char *rx;
static size_t rx_len;

static void
fill(int n)
{
	int i;

	for (i = 0; i < size; i++)
		msg[LWS_PRE + i] = (unsigned char)((n * 31 + i * 7) & 0xff);
}

static int
cb_server(struct lws *wsi, enum lws_callback_reasons reason, void *user,
	  void *in, size_t len)
{
	struct srv_pss *pss = (struct srv_pss *)user;

	switch (reason) {
	case LWS_CALLBACK_RECEIVE:
		/* lws delivers a message in rx-buffer sized pieces: reassemble */
		if (pss->pending) {
			lwsl_err("server: overlapping message\n");
			return -1;
		}
		if (lws_is_first_fragment(wsi))
			pss->len = 0;
		pss->buf = realloc(pss->buf, LWS_PRE + pss->len + len);
		if (!pss->buf)
			return -1;
		memcpy(pss->buf + LWS_PRE + pss->len, in, len);
		pss->len += len;
		if (!lws_is_final_fragment(wsi) || lws_remaining_packet_payload(wsi))
			break;
		pss->pending = 1;
		lws_callback_on_writable(wsi);
		break;
	case LWS_CALLBACK_SERVER_WRITEABLE:
		if (!pss->pending)
			break;
		if (lws_write(wsi, pss->buf + LWS_PRE, pss->len,
			      LWS_WRITE_BINARY) < (int)pss->len)
			return -1;
		pss->pending = 0;
		break;
	case LWS_CALLBACK_CLOSED:
		free(pss->buf);
		pss->buf = NULL;
		break;
	default:
		break;
	}

	return 0;
}

static int
cb_client(struct lws *wsi, enum lws_callback_reasons reason, void *user,
	  void *in, size_t len)
{
	switch (reason) {
	case LWS_CALLBACK_CLIENT_CONNECTION_ERROR:
		lwsl_err("client: connection error: %s\n",
			 in ? (char *)in : "(null)");
		failed = 1;
		done = 1;
		break;
	case LWS_CALLBACK_CLIENT_ESTABLISHED:
		established = 1;
		lws_callback_on_writable(wsi);
		break;
	case LWS_CALLBACK_CLIENT_WRITEABLE:
		if (sent >= count || sent > matched)
			break;
		fill(sent);
		if (lws_write(wsi, msg + LWS_PRE, (size_t)size,
			      LWS_WRITE_BINARY) < size) {
			failed = 1;
			done = 1;
			return -1;
		}
		sent++;
		break;
	case LWS_CALLBACK_CLIENT_RECEIVE:
		if (lws_is_first_fragment(wsi))
			rx_len = 0;
		if (rx_len + len > (size_t)size) {
			lwsl_err("client: echo longer than sent\n");
			failed = 1;
			done = 1;
			return -1;
		}
		memcpy(rx + rx_len, in, len);
		rx_len += len;
		if (!lws_is_final_fragment(wsi) || lws_remaining_packet_payload(wsi))
			break;
		if (rx_len != (size_t)size) {
			lwsl_err("client: unexpected echo length %d\n", (int)rx_len);
			failed = 1;
			done = 1;
			return -1;
		}
		fill(matched);
		if (memcmp(rx, msg + LWS_PRE, rx_len)) {
			lwsl_err("client: echo %d differs\n", matched);
			failed = 1;
			done = 1;
			return -1;
		}
		if (++matched == count) {
			done = 1;
			return -1; /* close */
		}
		lws_callback_on_writable(wsi);
		break;
	case LWS_CALLBACK_CLIENT_CLOSED:
		done = 1;
		break;
	default:
		break;
	}

	return 0;
}

static const struct lws_protocols protocols[] = {
	{ "lws-loopback-echo", cb_server, sizeof(struct srv_pss), 0, 0, NULL, 0 },
	{ "lws-loopback-client", cb_client, 0, 0, 0, NULL, 0 },
	LWS_PROTOCOL_LIST_TERM
};

int
main(int argc, const char **argv)
{
	struct lws_context_creation_info info;
	struct lws_client_connect_info ci;
	struct lws_vhost *cvh;
	lws_usec_t start, deadline;

	if (argc > 1)
		port = atoi(argv[1]);
	if (argc > 2)
		count = atoi(argv[2]);
	if (argc > 3)
		size = atoi(argv[3]);
	if (port <= 0 || count <= 0 || size <= 0 || size > 65536) {
		fprintf(stderr, "usage: lws-loopback [port] [count] [size]\n");
		return 2;
	}

	lws_set_log_level(argc > 4 ? atoi(argv[4]) : LLL_ERR | LLL_WARN,
			  emit_stdout);
	msg = malloc(LWS_PRE + (size_t)size);
	rx = malloc((size_t)size);
	if (!msg || !rx)
		return 1;

	memset(&info, 0, sizeof info);
	info.options = LWS_SERVER_OPTION_EXPLICIT_VHOSTS;
	context = lws_create_context(&info);
	if (!context) {
		printf("result=fail stage=context\n");
		return 1;
	}

	memset(&info, 0, sizeof info);
	info.port = port;
	info.iface = "127.0.0.1";
	info.protocols = protocols;
	info.vhost_name = "server";
	if (!lws_create_vhost(context, &info)) {
		printf("result=fail stage=server-vhost\n");
		lws_context_destroy(context);
		return 1;
	}

	memset(&info, 0, sizeof info);
	info.port = CONTEXT_PORT_NO_LISTEN;
	info.protocols = protocols;
	info.vhost_name = "client";
	cvh = lws_create_vhost(context, &info);
	if (!cvh) {
		printf("result=fail stage=client-vhost\n");
		lws_context_destroy(context);
		return 1;
	}

	memset(&ci, 0, sizeof ci);
	ci.context = context;
	ci.vhost = cvh;
	ci.address = "127.0.0.1";
	ci.port = port;
	ci.path = "/";
	ci.host = "127.0.0.1";
	ci.origin = "127.0.0.1";
	ci.protocol = "lws-loopback-echo";
	ci.local_protocol_name = "lws-loopback-client";
	if (!lws_client_connect_via_info(&ci)) {
		printf("result=fail stage=connect\n");
		lws_context_destroy(context);
		return 1;
	}

	start = lws_now_usecs();
	deadline = start + 30 * LWS_US_PER_SEC;
	while (!done && lws_now_usecs() < deadline)
		if (lws_service(context, 0) < 0)
			break;

	printf("result=%s established=%d sent=%d matched=%d count=%d size=%d "
	       "elapsed_ms=%lld\n",
	       !failed && matched == count ? "ok" : "fail", established, sent,
	       matched, count, size,
	       (long long)((lws_now_usecs() - start) / 1000));

	lws_context_destroy(context);
	free(msg);
	free(rx);

	return !failed && matched == count ? 0 : 1;
}
