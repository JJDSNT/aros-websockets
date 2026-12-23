/*
 * tcp-mem CONNECTIONS CYCLES WAIT_S - control for mem-probe without lws: opens
 * and closes loopback TCP connections with plain bsdsocket calls and prints
 * the system memory not given back, then again each 15 s for WAIT_S seconds.
 */
#include <sys/types.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <proto/bsdsocket.h>
#include <proto/dos.h>
#include <proto/exec.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

int
main(int argc, char **argv)
{
	int want = argc > 1 ? atoi(argv[1]) : 0, cycles = argc > 2 ? atoi(argv[2]) : 0;
	int wait = argc > 3 ? atoi(argv[3]) : 0, c, n, l, one = 1;
	static int a[256], b[256];
	static char buf[1024];
	struct sockaddr_in sa;
	long base = (long)AvailMem(MEMF_ANY);

	memset(&sa, 0, sizeof sa);
	sa.sin_len = sizeof sa;
	sa.sin_family = AF_INET;
	sa.sin_port = htons(7900);
	sa.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
	for (c = 0; c < cycles && want <= 256; c++) {
		l = socket(AF_INET, SOCK_STREAM, 0);
		setsockopt(l, SOL_SOCKET, SO_REUSEADDR, &one, sizeof one);
		if (bind(l, (struct sockaddr *)&sa, sizeof sa) || listen(l, 5))
			return 1;
		for (n = 0; n < want; n++) {
			a[n] = socket(AF_INET, SOCK_STREAM, 0);
			if (connect(a[n], (struct sockaddr *)&sa, sizeof sa))
				return 1;
			b[n] = accept(l, NULL, NULL);
			send(a[n], buf, sizeof buf, 0);
			recv(b[n], buf, sizeof buf, 0);
		}
		for (n = 0; n < want; n++) {
			CloseSocket(a[n]);
			CloseSocket(b[n]);
		}
		CloseSocket(l);
		printf("cycle %d connections=%d after=%ldK\n", c, want,
		       (base - (long)AvailMem(MEMF_ANY)) / 1024);
	}
	for (n = 0; n <= wait; n += 15) {
		printf("waited %ds: lost=%ldK free=%ldK\n", n,
		       (base - (long)AvailMem(MEMF_ANY)) / 1024, (long)AvailMem(MEMF_ANY) / 1024);
		fflush(stdout);
		if (n < wait)
			Delay(15 * 50);
	}
	return 0;
}
