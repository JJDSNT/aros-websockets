/*
 * clock-probe - resolution of the clocks lws relies on.
 * For each clock: clock_getres(), the smallest nonzero step seen while
 * spinning, and how many reads in 200 ms returned the same value.
 */
#include <stdio.h>
#include <time.h>
#include <sys/time.h>

static long long
ns(const struct timespec *t)
{
	return (long long)t->tv_sec * 1000000000LL + t->tv_nsec;
}

static void
probe(const char *name, clockid_t id)
{
	struct timespec res, a, b, start;
	long long step = -1, d;
	long reads = 0, same = 0;

	if (clock_getres(id, &res))
		res.tv_sec = res.tv_nsec = -1;
	clock_gettime(id, &start);
	a = start;
	do {
		clock_gettime(id, &b);
		reads++;
		d = ns(&b) - ns(&a);
		if (!d)
			same++;
		else if (d > 0 && (step < 0 || d < step))
			step = d;
		a = b;
	} while (ns(&b) - ns(&start) < 200000000LL && reads < 50000000);
	printf("%s getres_ns=%lld min_step_ns=%lld reads=%ld same=%ld\n", name,
	       ns(&res), step, reads, same);
}

int
main(void)
{
	struct timeval a, b;
	long long step = -1, d;
	int n;

	probe("CLOCK_MONOTONIC", CLOCK_MONOTONIC);
	probe("CLOCK_REALTIME", CLOCK_REALTIME);
	gettimeofday(&a, NULL);
	for (n = 0; n < 1000000; n++) {
		gettimeofday(&b, NULL);
		d = (b.tv_sec - a.tv_sec) * 1000000LL + (b.tv_usec - a.tv_usec);
		if (d > 0 && (step < 0 || d < step))
			step = d;
		a = b;
	}
	printf("gettimeofday min_step_us=%lld\n", step);

	return 0;
}
