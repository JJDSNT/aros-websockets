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
 *
 * It is better not to run out at all: the stack itself then cannot send, and
 * connections stall. A socket may hold 128 KB of unsent data by default (16 KB
 * on m68k, with a pool of 1 MB), so some 32 slow peers are enough. Once a
 * context has more than a few connections, new ones get a smaller buffer.
 * The numbers fit AROSTCP's defaults of today, not a limit of lws: a program
 * sets its own with lws_aros_set_send_buffer(), a build with the macros.
 *
 * A buffer of a single segment makes AROSTCP's loopback slow (its segments are
 * 16 KB: 3 MB/s, against 12 with 64 KB; port/tests/loop-sndbuf.c), so the size
 * is never less than four segments of the connection.
 *
 * All of this works around AROSTCP and is to go once the stack is corrected:
 * AT-M07, AT-P02 and AT-P03 in docs/arostcp/roadmap.md of aros-mdns.
 */
#include <errno.h>
#include <netinet/in.h>
#include <netinet/tcp.h>
#include <lws_aros.h>
#include <lws_aros_send.h>

#define PIECE	4096

#if !defined(LWS_AROS_SNDBUF_CONNECTIONS)
#define LWS_AROS_SNDBUF_CONNECTIONS	8
#endif
#if !defined(LWS_AROS_SNDBUF_BYTES)
#if defined(__mc68000__)
#define LWS_AROS_SNDBUF_BYTES	8192
#else
#define LWS_AROS_SNDBUF_BYTES	16384
#endif
#endif

static unsigned int roomy = LWS_AROS_SNDBUF_CONNECTIONS;
static unsigned int small = LWS_AROS_SNDBUF_BYTES;

/* for poll(): the stack was short of buffers since the last call */
volatile int lws_aros_nobufs;

void
lws_aros_set_send_buffer(unsigned int connections, unsigned int bytes)
{
	roomy = connections;
	small = bytes;
}

void
lws_aros_send_init(int fd)
{
	int low = PIECE;

	(void)setsockopt(fd, SOL_SOCKET, SO_SNDLOWAT, (void *)&low, sizeof(low));
}

void
lws_aros_send_connected(int fd, unsigned int others)
{
	int size = (int)small, seg = 0, now = 0;
	socklen_t len = sizeof(int);

	if (!size || others <= roomy ||
	    getsockopt(fd, IPPROTO_TCP, TCP_MAXSEG, (void *)&seg, &len))
		return;
	if (size < 4 * seg) {
		size = 4 * seg;
		len = sizeof(int);
		if (getsockopt(fd, SOL_SOCKET, SO_SNDBUF, (void *)&now, &len) ||
		    size >= now)
			return;
	}
	(void)setsockopt(fd, SOL_SOCKET, SO_SNDBUF, (void *)&size, sizeof(size));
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
