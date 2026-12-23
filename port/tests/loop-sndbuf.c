/*
 * loop-sndbuf - loopback throughput by send buffer, with bsdsocket alone (no
 * lws): one connection to 127.0.0.1, both ends in this task and nonblocking.
 * The writer keeps the socket full with writes of WRITE bytes for 2 s; the
 * reader takes what there is, at once or READ bytes each 2 ms (a slow reader).
 * AROSTCP's loopback segments are 16 KB with 16 MB or more free.
 */
#define __BSD_VISIBLE 1
#include <sys/types.h>
#include <sys/socket.h>
#include <sys/ioctl.h>
#include <netinet/in.h>
#include <netinet/tcp.h>
#include <proto/bsdsocket.h>
#include <errno.h>
#include <stdio.h>
#include <string.h>
#include <time.h>

static double
now(void)
{
	struct timespec t;

	clock_gettime(CLOCK_MONOTONIC, &t);
	return t.tv_sec + t.tv_nsec / 1e9;
}

int
main(void)
{
	static const int sizes[] = { 8192, 16384, 32768, 65536, 131072 }, writes[] = { 1000, 4096, 16384 };
	static char b[65536];
	struct sockaddr_in sa;
	int l, w, r, i, j, slow, n, seg, one = 1;
	long on = 1;
	socklen_t len;

	setvbuf(stdout, NULL, _IONBF, 0);
	for (slow = 0; slow < 2; slow++)
		for (j = 0; j < 3; j++)
			for (i = 0; i < 5; i++) {
				double t, last, gap = 0, got = 0;

				memset(&sa, 0, sizeof sa);
				sa.sin_len = sizeof sa;
				sa.sin_family = AF_INET;
				sa.sin_port = htons(7950 + slow * 15 + j * 5 + i);
				sa.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
				l = socket(AF_INET, SOCK_STREAM, 0);
				w = socket(AF_INET, SOCK_STREAM, 0);
				if (bind(l, (struct sockaddr *)&sa, sizeof sa) || listen(l, 1) ||
				    connect(w, (struct sockaddr *)&sa, sizeof sa) ||
				    (r = accept(l, NULL, NULL)) < 0)
					return 1;
				setsockopt(w, IPPROTO_TCP, TCP_NODELAY, (void *)&one, sizeof one);
				setsockopt(w, SOL_SOCKET, SO_SNDBUF, (void *)&sizes[i], sizeof(int));
				n = 65536;
				setsockopt(r, SOL_SOCKET, SO_RCVBUF, (void *)&n, sizeof n);
				len = sizeof seg;
				getsockopt(w, IPPROTO_TCP, TCP_MAXSEG, (void *)&seg, &len);
				IoctlSocket(w, FIONBIO, (char *)&on);
				IoctlSocket(r, FIONBIO, (char *)&on);
				t = last = now();
				while (now() - t < 2) {
					while (send(w, b, writes[j], 0) > 0)
						;
					n = recv(r, b, slow ? 4000 : sizeof b, 0);
					if (n > 0) {
						got += n;
						if (now() - last > gap)
							gap = now() - last;
						last = now();
					}
					if (slow || n <= 0) {
						struct timeval tv = { .tv_sec = 0 };

						tv.tv_usec = slow ? 2000 : 500;
						WaitSelect(0, NULL, NULL, NULL, &tv, NULL);
					}
				}
				printf("%s write=%-5d sndbuf=%-6d mss=%d %8.0f KB/s longest gap %4.0f ms\n",
				       slow ? "slow" : "fast", writes[j], sizes[i], seg, got / 2 / 1024, gap * 1000);
				CloseSocket(w); CloseSocket(r); CloseSocket(l);
			}
	return 0;
}
