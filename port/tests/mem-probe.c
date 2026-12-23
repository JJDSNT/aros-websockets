/*
 * mem-probe CONNECTIONS CYCLES [CERT KEY CA] - system memory lws uses on AROS.
 *
 * Each cycle creates a context, opens CONNECTIONS WebSocket connections from a
 * client vhost to a server vhost of the same context (so every connection
 * counts both ends), sends 1 KiB through each and destroys the context. Prints
 * the free memory lost at each point, in KiB; "after" that keeps growing from
 * cycle to cycle is a leak.
 */
#include <libwebsockets.h>
#include <proto/exec.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int up, echoed, failed;

static long
used(size_t base)
{
	return ((long)base - (long)AvailMem(MEMF_ANY)) / 1024;
}

struct pss { int pending; };

static int
cb(struct lws *wsi, enum lws_callback_reasons r, void *user, void *in, size_t len)
{
	static unsigned char buf[LWS_PRE + 1024];
	struct pss *p = user;

	(void)in;
	switch (r) {
	case LWS_CALLBACK_CLIENT_ESTABLISHED:
		up++;
		p->pending = 1;
		lws_callback_on_writable(wsi);
		break;
	case LWS_CALLBACK_CLIENT_CONNECTION_ERROR:
		failed++;
		break;
	case LWS_CALLBACK_RECEIVE:
		p->pending = 1;
		lws_callback_on_writable(wsi);
		break;
	case LWS_CALLBACK_CLIENT_RECEIVE:
		if (len && lws_is_final_fragment(wsi))
			echoed++;
		break;
	case LWS_CALLBACK_CLIENT_WRITEABLE:
	case LWS_CALLBACK_SERVER_WRITEABLE:
		if (p->pending && lws_write(wsi, buf + LWS_PRE, 1024, LWS_WRITE_BINARY) < 1024)
			return -1;
		p->pending = 0;
		break;
	default:
		break;
	}
	return 0;
}

static const struct lws_protocols protocols[] = {
	{ "m", cb, sizeof(struct pss), 1024, 0, NULL, 0 }, LWS_PROTOCOL_LIST_TERM
};

int
main(int argc, const char **argv)
{
	int want = argc > 1 ? atoi(argv[1]) : 20, cycles = argc > 2 ? atoi(argv[2]) : 5;
	const int tls = argc > 5;
	int c, n, asked, bad = 0;
	size_t base = 0;

	lws_set_log_level(LLL_ERR, NULL);
	for (c = 0; c < cycles; c++) {
		struct lws_context_creation_info info;
		struct lws_client_connect_info ci;
		struct lws_context *cx;
		struct lws_vhost *cli;
		long idle, open, after;
		lws_usec_t until;

		if (c == 1)		/* libraries and pools are in place now */
			base = AvailMem(MEMF_ANY);
		if (!c)
			base = AvailMem(MEMF_ANY);
		up = echoed = failed = asked = 0;
		memset(&info, 0, sizeof info);
		info.options = LWS_SERVER_OPTION_EXPLICIT_VHOSTS |
			       (tls ? LWS_SERVER_OPTION_DO_SSL_GLOBAL_INIT : 0);
		info.protocols = protocols;
		cx = lws_create_context(&info);
		if (!cx)
			return 1;
		info.port = CONTEXT_PORT_NO_LISTEN;
		info.vhost_name = "cli";
		if (tls)
			info.client_ssl_ca_filepath = argv[5];
		cli = lws_create_vhost(cx, &info);
		info.client_ssl_ca_filepath = NULL;
		info.port = 7800;
		info.vhost_name = "srv";
		if (tls) {
			info.ssl_cert_filepath = argv[3];
			info.ssl_private_key_filepath = argv[4];
		}
		if (!cli || !lws_create_vhost(cx, &info))
			return 1;
		idle = used(base);

		until = lws_now_usecs() + 60 * LWS_US_PER_SEC;
		while (echoed < want && !failed && lws_now_usecs() < until) {
			if (asked < want && asked - echoed < 4) {
				memset(&ci, 0, sizeof ci);
				ci.context = cx;
				ci.vhost = cli;
				ci.address = "127.0.0.1";
				ci.host = ci.origin = "peer.test";
				ci.port = 7800;
				ci.path = "/";
				ci.protocol = "m";
				ci.ssl_connection = tls ? LCCSCF_USE_SSL : 0;
				if (!lws_client_connect_via_info(&ci))
					failed++;
				asked++;
				lws_cancel_service(cx);
			}
			lws_service(cx, 0);
		}
		open = used(base);
		n = echoed;
		lws_context_destroy(cx);
		after = used(base);
		printf("cycle %d tls=%d connections=%d idle=%ldK open=%ldK per_connection=%ldB after=%ldK\n",
		       c, tls, n, idle, open, n ? (open - idle) * 1024 / n : 0, after);
		fflush(stdout);
		bad |= n != want;
	}
	printf("result=%s free=%luK\n", bad ? "fail" : "ok",
	       (unsigned long)(AvailMem(MEMF_ANY) / 1024));
	return bad;
}
