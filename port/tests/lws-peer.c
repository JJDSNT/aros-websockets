/*
 * lws-peer - libwebsockets end of an interoperability check against an
 * independent peer (port/tests/peer.py).
 *
 *   lws-peer client HOST ADDRESS PORT COUNT SIZE [CA_FILE]
 *     Connect to ws://ADDRESS:PORT/ (wss:// when CA_FILE is given; the
 *     server certificate is verified against CA_FILE for name HOST), send
 *     COUNT patterned binary messages of SIZE bytes, one in flight, and check
 *     every echo.
 *   lws-peer server PORT COUNT [CERT_FILE KEY_FILE]
 *     (wss:// with a certificate and key.)
 *     Echo binary messages on 0.0.0.0:PORT, any number of connections at
 *     once, until COUNT messages in all have been echoed and a connection
 *     has closed. Reports the peak of simultaneous connections and, on AROS,
 *     the free memory before and at the peak.
 *
 * Environment: LWS_PEER_LOG (lws log level), LWS_PEER_FDLIMIT (set
 * fd_limit_per_thread: lws' small lookup scheme, no ceiling on descriptor
 * numbers). Prints one result= line; exits 0 only on success. 60 s deadline;
 * LWS_PEER_TIMEOUT=S sets it and lws' network timeouts, for slow machines.
 */
#include <libwebsockets.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#if defined(__AROS__)
#include <proto/exec.h>
#define FREE_MEM() ((long long)AvailMem(MEMF_ANY))
#else
#define FREE_MEM() (-1LL)
#endif

static int count, size, sent, matched, failed, done, established, echoed;
static int live, peak;
static long long mem_start, mem_peak;
static unsigned char *msg, *rx;
static size_t rx_len;

static void
emit_stdout(int level, const char *line)
{
	(void)level;
	fputs(line, stdout);
	fflush(stdout);
}

static void
fill(unsigned char *p, int n)
{
	int i;

	for (i = 0; i < size; i++)
		p[i] = (unsigned char)((n * 31 + i * 7) & 0xff);
}

static int
fail(const char *why)
{
	lwsl_err("%s\n", why);
	failed = 1;
	done = 1;

	return -1;
}

static int
cb_client(struct lws *wsi, enum lws_callback_reasons reason, void *user,
	  void *in, size_t len)
{
	(void)user;

	switch (reason) {
	case LWS_CALLBACK_CLIENT_CONNECTION_ERROR:
		lwsl_err("connection error: %s\n", in ? (char *)in : "(null)");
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
		fill(msg + LWS_PRE, sent);
		if (lws_write(wsi, msg + LWS_PRE, (size_t)size,
			      LWS_WRITE_BINARY) < size)
			return fail("write failed");
		sent++;
		break;
	case LWS_CALLBACK_CLIENT_RECEIVE:
		if (lws_is_first_fragment(wsi))
			rx_len = 0;
		if (rx_len + len > (size_t)size)
			return fail("echo longer than sent");
		memcpy(rx + rx_len, in, len);
		rx_len += len;
		if (!lws_is_final_fragment(wsi) || lws_remaining_packet_payload(wsi))
			break;
		fill(msg + LWS_PRE, matched);
		if (rx_len != (size_t)size || memcmp(rx, msg + LWS_PRE, rx_len))
			return fail("echo differs");
		if (++matched == count) {
			done = 1;
			lws_close_reason(wsi, LWS_CLOSE_STATUS_NORMAL, NULL, 0);
			return -1;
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

struct srv_pss {
	unsigned char	*buf;
	size_t		len;
	int		pending;
};

static int
cb_server(struct lws *wsi, enum lws_callback_reasons reason, void *user,
	  void *in, size_t len)
{
	struct srv_pss *pss = (struct srv_pss *)user;

	switch (reason) {
	case LWS_CALLBACK_ESTABLISHED:
		established++;
		if (++live > peak) {
			peak = live;
			mem_peak = FREE_MEM();
		}
		break;
	case LWS_CALLBACK_RECEIVE:
		if (pss->pending)
			return fail("overlapping message");
		if (lws_is_first_fragment(wsi))
			pss->len = 0;
		pss->buf = realloc(pss->buf, LWS_PRE + pss->len + len);
		if (!pss->buf)
			return fail("out of memory");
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
			return fail("write failed");
		pss->pending = 0;
		echoed++;
		break;
	case LWS_CALLBACK_CLOSED:
		live--;
		free(pss->buf);
		pss->buf = NULL;
		if (echoed >= count)
			done = 1;
		break;
	default:
		break;
	}

	return 0;
}

static const struct lws_protocols client_protocols[] = {
	{ "lws-peer-client", cb_client, 0, 0, 0, NULL, 0 },
	LWS_PROTOCOL_LIST_TERM
};

static const struct lws_protocols server_protocols[] = {
	{ "lws-peer-echo", cb_server, sizeof(struct srv_pss), 0, 0, NULL, 0 },
	LWS_PROTOCOL_LIST_TERM
};

static int
usage(void)
{
	fprintf(stderr, "usage: lws-peer client HOST ADDRESS PORT COUNT SIZE "
		"[CA_FILE]\n       lws-peer server PORT COUNT [CERT_FILE KEY_FILE]\n");

	return 2;
}

int
main(int argc, const char **argv)
{
	struct lws_context_creation_info info;
	struct lws_client_connect_info ci;
	struct lws_context *context;
	const char *ca = NULL;
	lws_usec_t start, deadline;
	int limit = 60;
	int client, ok;

	if (argc < 2)
		return usage();
	client = !strcmp(argv[1], "client");
	if (client ? argc < 7 : (strcmp(argv[1], "server") || argc < 4))
		return usage();

	lws_set_log_level(getenv("LWS_PEER_LOG") ?
			  atoi(getenv("LWS_PEER_LOG")) : LLL_ERR | LLL_WARN,
			  emit_stdout);

	memset(&info, 0, sizeof info);
	/* LWS_PEER_FDLIMIT=N: lws' small lookup scheme, fd_limit_per_thread N */
	if (getenv("LWS_PEER_FDLIMIT"))
		info.fd_limit_per_thread = (unsigned int)atoi(getenv("LWS_PEER_FDLIMIT"));
	if (getenv("LWS_PEER_TIMEOUT")) {
		limit = atoi(getenv("LWS_PEER_TIMEOUT"));
		info.timeout_secs = info.connect_timeout_secs =
			info.timeout_secs_ah_idle = (unsigned int)limit;
	}
	if (client) {
		count = atoi(argv[5]);
		size = atoi(argv[6]);
		ca = argc > 7 ? argv[7] : NULL;
		info.port = CONTEXT_PORT_NO_LISTEN;
		info.protocols = client_protocols;
		if (ca) {
#if defined(LWS_WITH_TLS)
			info.options = LWS_SERVER_OPTION_DO_SSL_GLOBAL_INIT;
			info.client_ssl_ca_filepath = ca;
#else
			fprintf(stderr, "built without TLS\n");
			return 2;
#endif
		}
	} else {
		count = atoi(argv[3]);
		size = 1;
		info.port = atoi(argv[2]);
		info.protocols = server_protocols;
#if defined(LWS_WITH_TLS)
		if (argc > 5) {
			info.options = LWS_SERVER_OPTION_DO_SSL_GLOBAL_INIT;
			info.ssl_cert_filepath = argv[4];
			info.ssl_private_key_filepath = argv[5];
		}
#endif
	}
	if (count <= 0 || size <= 0 || size > 1048576)
		return usage();

	msg = malloc(LWS_PRE + (size_t)size);
	rx = malloc((size_t)size);
	if (!msg || !rx)
		return 1;

	context = lws_create_context(&info);
	if (!context) {
		printf("result=fail stage=context\n");
		return 1;
	}

	if (client) {
		memset(&ci, 0, sizeof ci);
		ci.context = context;
		ci.address = argv[3];
		ci.port = atoi(argv[4]);
		ci.path = "/";
		ci.host = argv[2];
		ci.origin = argv[2];
		ci.local_protocol_name = "lws-peer-client";
		if (ca)
			ci.ssl_connection = LCCSCF_USE_SSL;
		if (!lws_client_connect_via_info(&ci)) {
			printf("result=fail stage=connect\n");
			lws_context_destroy(context);
			return 1;
		}
	} else
		printf("listening port=%d\n", info.port);
	fflush(stdout);

	mem_start = FREE_MEM();
	start = lws_now_usecs();
	deadline = start + limit * LWS_US_PER_SEC;
	while (!done && lws_now_usecs() < deadline)
		if (lws_service(context, 0) < 0)
			break;

	if (client) {
		ok = !failed && matched == count;
		printf("result=%s role=client tls=%d established=%d sent=%d "
		       "matched=%d count=%d size=%d elapsed_ms=%lld\n",
		       ok ? "ok" : "fail", ca != NULL, established, sent,
		       matched, count, size,
		       (long long)((lws_now_usecs() - start) / 1000));
	} else {
		ok = !failed && echoed >= count;
		printf("result=%s role=server connections=%d echoed=%d "
		       "count=%d elapsed_ms=%lld peak=%d mem_start=%lld "
		       "mem_peak=%lld\n", ok ? "ok" : "fail",
		       established, echoed, count,
		       (long long)((lws_now_usecs() - start) / 1000), peak,
		       mem_start, mem_peak);
	}

	lws_context_destroy(context);
	free(msg);
	free(rx);

	return ok ? 0 : 1;
}
