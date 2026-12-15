/*
 * poll.h - poll() for AROS, implemented over bsdsocket.library WaitSelect().
 * Covers socket descriptors only. posixc files and pipes share the same
 * system-wide numbering (fd.library), but WaitSelect cannot wait on them.
 * No limit on descriptor numbers beyond the stack's own.
 */
#ifndef LWS_AROS_POLL_H
#define LWS_AROS_POLL_H

#define POLLIN     0x0001
#define POLLPRI    0x0002
#define POLLOUT    0x0004
#define POLLERR    0x0008
#define POLLHUP    0x0010
#define POLLNVAL   0x0020
#define POLLRDNORM 0x0040
#define POLLWRNORM POLLOUT

typedef unsigned int nfds_t;

struct pollfd {
	int   fd;
	short events;
	short revents;
};

int poll(struct pollfd *fds, nfds_t nfds, int timeout_ms);

#endif
