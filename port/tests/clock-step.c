/*
 * clock-step SECONDS - does CLOCK_MONOTONIC jump? Prints each advance of more
 * than 0.5 s between two readings made as fast as possible.
 */
#include <stdio.h>
#include <stdlib.h>
#include <time.h>

static double
now(clockid_t c)
{
	struct timespec t;

	clock_gettime(c, &t);
	return (double)t.tv_sec + (double)t.tv_nsec / 1e9;
}

int
main(int argc, char **argv)
{
	double a = now(CLOCK_MONOTONIC), end = a + (argc > 1 ? atoi(argv[1]) : 60), b;
	int n = 0;

	for (; a < end; a = b) {
		b = now(CLOCK_MONOTONIC);
		if (b - a > 0.5 || b < a - 0.001) {
			printf("step %+.3f s\n", b - a);
			n++;
		}
	}
	printf("steps=%d\n", n);
	return 0;
}
