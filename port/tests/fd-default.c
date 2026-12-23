/*
 * fd-default [LIMIT] - the descriptor default on AROS: creates a context with
 * info.fd_limit_per_thread = LIMIT (0: the default) after opening enough
 * sockets for later descriptor numbers to pass 2560, and connects a client to
 * its own server through them. Prints the limit chosen and the free memory.
 */
#include <libwebsockets.h>
#include <proto/exec.h>
#include <proto/bsdsocket.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int done, ok, highest;
/* the port's choice for a context that sets no limit */
unsigned int lws_aros_fd_limit(unsigned int threads, unsigned int own);

/* what one descriptor lookup costs when it walks a full table */
static double
walk_ns(void)
{
	static volatile struct { void *wsi; int fd; } slot[2560];
	lws_usec_t t = lws_now_usecs();
	int r, n, hits = 0;

	for (r = 0; r < 200; r++)
		for (n = 0; n < 2560; n++)
			hits += slot[n].fd == 1;
	return hits ? -1 : (double)(lws_now_usecs() - t) * 1000 / 200;
}

static int
cb(struct lws *wsi, enum lws_callback_reasons r, void *user, void *in, size_t len)
{
	(void)user; (void)in; (void)len;
	if (r == LWS_CALLBACK_CLIENT_ESTABLISHED) {
		highest = lws_get_socket_fd(wsi);
		ok = done = 1;
	}
	if (r == LWS_CALLBACK_CLIENT_CONNECTION_ERROR)
		done = 1;
	return 0;
}

static const struct lws_protocols protocols[] = {
	{ "t", cb, 0, 64, 0, NULL, 0 }, LWS_PROTOCOL_LIST_TERM
};

int
main(int argc, char **argv)
{
	struct lws_context_creation_info info;
	struct lws_client_connect_info ci;
	struct lws_context *cx;
	static int held[2700];
	lws_usec_t until;
	unsigned int chosen;
	int n, opened = 0;

	for (n = 0; n < 2700; n++)
		if ((held[n] = socket(AF_INET, SOCK_DGRAM, 0)) >= 0)
			opened++;
	lws_set_log_level(LLL_ERR | LLL_WARN, NULL);
	memset(&info, 0, sizeof info);
	info.port = 7790;
	info.protocols = protocols;
	info.fd_limit_per_thread = argc > 1 ? (unsigned int)atoi(argv[1]) : 0;
	n = (int)(AvailMem(MEMF_ANY) >> 20);
	chosen = lws_aros_fd_limit(1, LWS_FD_LIMIT_PER_THREAD_MIN);
	cx = lws_create_context(&info);
	if (cx) {
		memset(&ci, 0, sizeof ci);
		ci.context = cx;
		ci.address = ci.host = ci.origin = "127.0.0.1";
		ci.port = info.port;
		ci.path = "/";
		ci.protocol = "t";
		if (!lws_client_connect_via_info(&ci))
			done = 1;
		until = lws_now_usecs() + 15 * LWS_US_PER_SEC;
		while (!done && lws_now_usecs() < until && lws_service(cx, 0) >= 0)
			;
		lws_context_destroy(cx);
	}
	printf("%s: free=%dMB held=%d client_fd=%d default=%u asked=%u walk=%.0fns\n",
	       ok ? "ok" : "FAIL", n, opened, highest, chosen,
	       info.fd_limit_per_thread, walk_ns());
	for (n = 0; n < 2700; n++)
		if (held[n] >= 0)
			CloseSocket(held[n]);
	return !ok;
}
