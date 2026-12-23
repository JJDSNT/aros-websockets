/*
 * lws-serve PORT ORIGIN - an http server with one public mount on ORIGIN and
 * a password-protected one on ORIGIN/private, for port/tests/check-serve.py:
 * what a request can reach through AmigaDOS path rules. Stops after 40 s or
 * when /quit is asked for.
 */
#include <libwebsockets.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int quit;

static int
cb(struct lws *wsi, enum lws_callback_reasons reason, void *user, void *in,
   size_t len)
{
	if (reason == LWS_CALLBACK_HTTP && !strcmp(lws_get_protocol(wsi)->name, "quit"))
		quit = 1;

	return lws_callback_http_dummy(wsi, reason, user, in, len);
}

static const struct lws_protocols protocols[] = {
	{ "http", cb, 0, 0, 0, NULL, 0 },
	{ "quit", cb, 0, 0, 0, NULL, 0 },
	LWS_PROTOCOL_LIST_TERM
};

int
main(int argc, const char **argv)
{
	struct lws_context_creation_info info;
	struct lws_http_mount pub, priv, stop;
	static const struct lws_protocol_vhost_options any = {
		NULL, NULL, "*", "application/octet-stream" };
	struct lws_context *context;
	lws_usec_t deadline;
	char privdir[256];

	if (argc < 3)
		return 2;
	snprintf(privdir, sizeof privdir, "%s%sprivate", argv[2],
		 argv[2][strlen(argv[2]) - 1] == ':' ? "" : "/");
	lws_set_log_level(LLL_ERR | LLL_WARN | LLL_NOTICE, NULL);

	memset(&stop, 0, sizeof stop);
	stop.mountpoint = "/quit";
	stop.mountpoint_len = 5;
	stop.origin = "quit";
	stop.origin_protocol = LWSMPRO_CALLBACK;
	stop.protocol = "quit";
	memset(&pub, 0, sizeof pub);
	pub.mountpoint = "/";
	pub.mountpoint_len = 1;
	pub.origin = argv[2];
	pub.def = "index.html";
	pub.origin_protocol = LWSMPRO_FILE;
	pub.extra_mimetypes = &any;
	pub.mount_next = &stop;
	priv = pub;
	priv.mountpoint = "/private";
	priv.mountpoint_len = 8;
	priv.origin = privdir;
	priv.basic_auth_login_file = "SYS:logins";
	priv.mount_next = &pub;

	memset(&info, 0, sizeof info);
	info.port = atoi(argv[1]);
	info.protocols = protocols;
	info.mounts = &priv;
	context = lws_create_context(&info);
	if (!context)
		return 1;
	deadline = lws_now_usecs() + 40 * LWS_US_PER_SEC;
	while (!quit && lws_now_usecs() < deadline)
		if (lws_service(context, 0) < 0)
			break;
	lws_context_destroy(context);
	printf("done quit=%d\n", quit);

	return 0;
}
