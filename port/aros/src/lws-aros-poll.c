/*
 * poll() over bsdsocket.library WaitSelect() for AROS.
 * Negative descriptors are ignored, as poll() specifies. Exceptional
 * conditions map to POLLPRI. Descriptors at or above FD_SETSIZE fail with
 * EINVAL instead of overrunning the fd_set.
 */
#include <errno.h>
#include <string.h>
#include <sys/select.h>
#include <poll.h>

int
poll(struct pollfd *fds, nfds_t nfds, int timeout_ms)
{
	fd_set r, w, e;
	struct timeval tv, *ptv = NULL;
	int maxfd = -1, n;
	nfds_t i;

	FD_ZERO(&r);
	FD_ZERO(&w);
	FD_ZERO(&e);

	for (i = 0; i < nfds; i++) {
		fds[i].revents = 0;
		if (fds[i].fd < 0)
			continue;
		if (fds[i].fd >= FD_SETSIZE) {
			errno = EINVAL;
			return -1;
		}
		if (fds[i].events & (POLLIN | POLLRDNORM))
			FD_SET(fds[i].fd, &r);
		if (fds[i].events & POLLOUT)
			FD_SET(fds[i].fd, &w);
		FD_SET(fds[i].fd, &e);
		if (fds[i].fd > maxfd)
			maxfd = fds[i].fd;
	}

	if (timeout_ms >= 0) {
		tv.tv_sec = timeout_ms / 1000;
		tv.tv_usec = (timeout_ms % 1000) * 1000;
		ptv = &tv;
	}

	n = WaitSelect(maxfd + 1, &r, &w, &e, ptv, NULL);
	if (n <= 0)
		return n;

	n = 0;
	for (i = 0; i < nfds; i++) {
		if (fds[i].fd < 0)
			continue;
		if (FD_ISSET(fds[i].fd, &r))
			fds[i].revents |= fds[i].events & (POLLIN | POLLRDNORM);
		if (FD_ISSET(fds[i].fd, &w))
			fds[i].revents |= POLLOUT;
		if (FD_ISSET(fds[i].fd, &e))
			fds[i].revents |= POLLPRI;
		if (fds[i].revents)
			n++;
	}

	return n;
}
