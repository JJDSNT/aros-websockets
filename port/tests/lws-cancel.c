/*
 * lws-cancel - cross-thread lws_cancel_service() check.
 *
 * The main thread services an idle context (no connections, no timers due).
 * It first measures how many service-loop iterations happen in an idle
 * second: a loop that cannot really wait shows up as a large count. Then a
 * second thread calls lws_cancel_service() <count> times, each after the
 * previous wake was seen, and the latency from cancel to
 * LWS_CALLBACK_EVENT_WAIT_CANCELLED is measured.
 *
 * usage: lws-cancel [count] [loglevel]
 */
#include <libwebsockets.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

static struct lws_context *context;
static volatile int wakes, requested, stop;
static volatile lws_usec_t t_cancel;
static lws_usec_t worst, total;
static int count = 20;

static void
emit_stdout(int level, const char *line)
{
	(void)level;
	fputs(line, stdout);
	fflush(stdout);
}

static int
cb(struct lws *wsi, enum lws_callback_reasons reason, void *user, void *in,
   size_t len)
{
	(void)wsi; (void)user; (void)in; (void)len;

	if (reason == LWS_CALLBACK_EVENT_WAIT_CANCELLED && requested > wakes) {
		lws_usec_t d = lws_now_usecs() - t_cancel;

		total += d;
		if (d > worst)
			worst = d;
		wakes++;
	}

	return 0;
}

static const struct lws_protocols protocols[] = {
	{ "lws-cancel", cb, 0, 0, 0, NULL, 0 },
	LWS_PROTOCOL_LIST_TERM
};

static void *
canceller(void *arg)
{
	int n;

	(void)arg;
	usleep(1500000); /* let the idle measurement finish */
	for (n = 0; n < count && !stop; n++) {
		while (wakes < n && !stop)
			usleep(2000);
		usleep(20000);
		t_cancel = lws_now_usecs();
		requested = n + 1;
		lws_cancel_service(context);
	}

	return NULL;
}

int
main(int argc, const char **argv)
{
	struct lws_context_creation_info info;
	lws_usec_t start, idle_end, deadline;
	long idle_iterations = 0;
	pthread_t t;

	if (argc > 1)
		count = atoi(argv[1]);
	lws_set_log_level(argc > 2 ? atoi(argv[2]) : LLL_ERR | LLL_WARN,
			  emit_stdout);

	memset(&info, 0, sizeof info);
	info.port = CONTEXT_PORT_NO_LISTEN;
	info.protocols = protocols;
	context = lws_create_context(&info);
	if (!context) {
		printf("result=fail stage=context\n");
		return 1;
	}

	if (pthread_create(&t, NULL, canceller, NULL)) {
		printf("result=fail stage=thread\n");
		lws_context_destroy(context);
		return 1;
	}

	start = lws_now_usecs();
	idle_end = start + LWS_US_PER_SEC;
	deadline = start + 20 * LWS_US_PER_SEC;

	while (lws_now_usecs() < idle_end) {
		if (lws_service(context, 0) < 0)
			break;
		idle_iterations++;
	}

	while (wakes < count && lws_now_usecs() < deadline)
		if (lws_service(context, 0) < 0)
			break;

	stop = 1;
	pthread_join(t, NULL);

	printf("result=%s wakes=%d count=%d idle_iterations_1s=%ld "
	       "mean_wake_us=%lld worst_wake_us=%lld\n",
	       wakes == count && idle_iterations < 100 ? "ok" : "fail",
	       wakes, count, idle_iterations,
	       wakes ? (long long)(total / wakes) : -1LL, (long long)worst);

	lws_context_destroy(context);

	return wakes == count && idle_iterations < 100 ? 0 : 1;
}
