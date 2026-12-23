/*
 * The connections a context is sized for when the program leaves
 * info.fd_limit_per_thread at 0.
 *
 * lws would size its tables to the process' descriptor limit and index them by
 * descriptor number. AROS has no such limit, and numbers are system-wide: a
 * busy system hands out numbers past any fixed table. So on AROS the tables
 * are always sized to a count of connections, and this is the count.
 */
#include <exec/memory.h>
#include <proto/exec.h>

/* system memory an open WebSocket connection takes, measured (W0 evidence) */
#define CONN_COST	(10 * 1024)
/* the share of free memory to plan for, as AROSTCP's mb_autosize() does */
#define MEM_SHARE	8
/* what upstream falls back to without a process limit */
#define CONN_MAX	2560
/* what lws_context_info_defaults() gives a small client over lws' own needs */
#define CONN_MIN	6

/* own: what lws itself needs, LWS_FD_LIMIT_PER_THREAD_MIN */
unsigned int
lws_aros_fd_limit(unsigned int threads, unsigned int own)
{
	/* an estimate of what fits, not an allocation: unused room costs a
	 * few tens of bytes per connection */
	unsigned long n = (unsigned long)AvailMem(MEMF_ANY) / MEM_SHARE /
			  CONN_COST / (threads ? threads : 1);

	if (n < CONN_MIN)
		n = CONN_MIN;
	n += own;

	return n > CONN_MAX ? CONN_MAX : (unsigned int)n;
}
