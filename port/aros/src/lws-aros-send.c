/*
 * send() for lws' TCP connections on AROS.
 *
 * AROSTCP keeps the unsent data of all connections in one pool of buffers, 4 MB
 * by default (mbconf.maxmem). When many peers read slowly it runs out, and
 * send() fails with ENOBUFS, which Linux does not do for TCP. lws would close
 * the connection in the middle of a transfer. It only means "not now".
 *
 * Trying again is safe only if nothing was taken. The stack takes a write in
 * several steps when the socket has room for a part of it, and an ENOBUFS in a
 * later step hides that the earlier ones went through. So no write is larger
 * than the low water mark: then the socket has room for all of it or refuses.
 * 4 KB is the smallest send buffer AROSTCP gives a socket.
 */
#include <errno.h>
#include <lws_aros_send.h>

#define PIECE	4096

/* for poll(): the stack was short of buffers since the last call */
volatile int lws_aros_nobufs;

void
lws_aros_send_init(int fd)
{
	int low = PIECE;

	(void)setsockopt(fd, SOL_SOCKET, SO_SNDLOWAT, (void *)&low, sizeof(low));
}

ssize_t
lws_aros_send(int fd, const void *buf, size_t len, int flags)
{
	const char *p = buf;
	size_t done = 0, n;
	ssize_t r;

	do {
		n = len - done > PIECE ? PIECE : len - done;
		r = send(fd, (void *)(p + done), n, flags);
		if (r < 0) {
			if (errno == ENOBUFS) {
				lws_aros_nobufs = 1;
				errno = EWOULDBLOCK;
			}
			return done ? (ssize_t)done : -1;
		}
		done += (size_t)r;
	} while (done < len && (size_t)r == n);

	return (ssize_t)done;
}
