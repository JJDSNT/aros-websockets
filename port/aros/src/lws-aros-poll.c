/*
 * poll() over bsdsocket.library WaitSelect() for AROS.
 *
 * Negative descriptors are ignored, as poll() specifies. Exceptional
 * conditions map to POLLPRI.
 *
 * The bitmaps are sized to the highest descriptor asked for, not to
 * FD_SETSIZE (64). Descriptor numbers come from fd.library and are
 * system-wide, shared by every task's files and sockets (AROS-CRT-2): a
 * program with a few sockets gets numbers past 64 once other tasks hold
 * enough descriptors. WaitSelect() takes bitmaps of any size up to the
 * stack's descriptor table, which grows to cover every number it hands
 * out. Up to POLL_STACK_FDS descriptors the bitmaps live on the stack;
 * beyond, one allocation per call holds all three.
 */
#include <errno.h>
#include <stdlib.h>
#include <string.h>
#include <sys/select.h>
#include <poll.h>
#include <exec/types.h>

/* lws-aros-wake.c */
ULONG lws_aros_wake_mask(int *fd);
/* lws-aros-send.c */
extern volatile int lws_aros_nobufs;

#define POLL_STACK_FDS	1024
#define WORDS(nfd)	(((nfd) + NFDBITS - 1) / NFDBITS)
#define BSET(m, fd)	((m)[(fd) / NFDBITS] |= (fd_mask)1 << ((fd) % NFDBITS))
#define BISSET(m, fd)	(((m)[(fd) / NFDBITS] >> ((fd) % NFDBITS)) & 1)

int
poll(struct pollfd *fds, nfds_t nfds, int timeout_ms)
{
	fd_mask stack[3 * WORDS(POLL_STACK_FDS)], *heap = NULL, *r, *w, *e;
	struct timeval tv, *ptv = NULL;
	int maxfd = -1, n, wake_fd = -1;
	size_t words;
	ULONG wake, sigs;
	nfds_t i;

	/*
	 * Sockets with unsent data still count as writable when the stack has
	 * run out of buffers: give it a moment instead of spinning
	 */
	if (lws_aros_nobufs && timeout_ms) {
		struct timeval moment;

		moment.tv_sec = 0;
		moment.tv_usec = 5000;
		lws_aros_nobufs = 0;
		WaitSelect(0, NULL, NULL, NULL, &moment, NULL);
	}

	for (i = 0; i < nfds; i++)
		if (fds[i].fd > maxfd)
			maxfd = fds[i].fd;

	/*
	 * A task that services an lws context also waits for its wake signal
	 * (lws_aros_wake.h): it marks the stand-in descriptor readable.
	 */
	wake = lws_aros_wake_mask(&wake_fd);
	if (wake_fd > maxfd)
		maxfd = wake_fd;

	words = WORDS(maxfd + 1);
	if (!words)
		words = 1;
	if (words > WORDS(POLL_STACK_FDS)) {
		heap = malloc(3 * words * sizeof(fd_mask));
		if (!heap) {
			errno = ENOMEM;
			return -1;
		}
		r = heap;
	} else
		r = stack;
	w = r + words;
	e = w + words;
	memset(r, 0, 3 * words * sizeof(fd_mask));

	for (i = 0; i < nfds; i++) {
		fds[i].revents = 0;
		if (fds[i].fd < 0)
			continue;
		if (fds[i].events & (POLLIN | POLLRDNORM))
			BSET(r, fds[i].fd);
		if (fds[i].events & POLLOUT)
			BSET(w, fds[i].fd);
		BSET(e, fds[i].fd);
	}

	if (timeout_ms >= 0) {
		tv.tv_sec = timeout_ms / 1000;
		tv.tv_usec = (timeout_ms % 1000) * 1000;
		ptv = &tv;
	}

	sigs = wake;
	n = WaitSelect(maxfd + 1, (fd_set *)r, (fd_set *)w, (fd_set *)e, ptv,
		       wake ? &sigs : NULL);
	if (n < 0)
		goto out;
	if (!n)
		/* woken by a signal or timed out: no descriptor is ready */
		memset(r, 0, 3 * words * sizeof(fd_mask));
	if (wake && (sigs & wake) && wake_fd >= 0)
		BSET(r, wake_fd);
	else if (!n)
		goto out;

	n = 0;
	for (i = 0; i < nfds; i++) {
		if (fds[i].fd < 0)
			continue;
		if (BISSET(r, fds[i].fd))
			fds[i].revents |= fds[i].events & (POLLIN | POLLRDNORM);
		if (BISSET(w, fds[i].fd))
			fds[i].revents |= POLLOUT;
		if (BISSET(e, fds[i].fd))
			fds[i].revents |= POLLPRI;
		if (fds[i].revents)
			n++;
	}

out:
	free(heap);
	return n;
}
