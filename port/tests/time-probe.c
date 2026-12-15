/*
 * time-probe - what the C runtime says the time is, for comparison with the
 * host's UTC clock: time(), gettimeofday(), clock_gettime(CLOCK_REALTIME),
 * and gmtime()/localtime() of time().
 */
#include <stdio.h>
#include <time.h>
#include <sys/time.h>

int
main(void)
{
	struct timespec ts;
	struct timeval tv;
	time_t t = time(NULL);
	char g[64], l[64];

	gettimeofday(&tv, NULL);
	clock_gettime(CLOCK_REALTIME, &ts);
	strftime(g, sizeof g, "%Y-%m-%d %H:%M:%S", gmtime(&t));
	strftime(l, sizeof l, "%Y-%m-%d %H:%M:%S", localtime(&t));
	printf("time=%lld gettimeofday=%lld realtime=%lld gmtime=\"%s\" "
	       "localtime=\"%s\"\n", (long long)t, (long long)tv.tv_sec,
	       (long long)ts.tv_sec, g, l);

	return 0;
}
