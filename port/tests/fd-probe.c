/*
 * fd-probe - how many socket descriptors a task gets on AROS, which numbers
 * they carry, and whether WaitSelect() handles descriptors past FD_SETSIZE.
 *
 *   fd-probe info              limits, and how file and socket numbers mix
 *   fd-probe open MAX          open UDP sockets until failure or MAX
 *   fd-probe select            WaitSelect() on a socket numbered >= 64
 *   fd-probe hold N SECONDS    keep N sockets open (to push other tasks' numbers up)
 *
 * Every line is "key=value", one result per line.
 */
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/types.h>
#include <sys/socket.h>
#include <sys/select.h>
#include <sys/time.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <proto/exec.h>
#include <proto/dos.h>
#include <proto/bsdsocket.h>
#include <bsdsocket/socketbasetags.h>

#define MAXS 4096

static int s[MAXS];

static LONG
dtablesize(void)
{
	IPTR v = 0;

	if (SocketBaseTags(SBTM_GETREF(SBTC_DTABLESIZE), (IPTR)&v, TAG_END))
		return -1;
	return (LONG)v;
}

static int
open_until(int max)
{
	int n;
	struct timeval t0, t1;

	gettimeofday(&t0, NULL);
	for (n = 0; n < max && n < MAXS; n++) {
		s[n] = socket(AF_INET, SOCK_DGRAM, 0);
		if (s[n] < 0) {
			printf("open_fail_at=%d errno=%d (%s)\n", n, errno, strerror(errno));
			break;
		}
	}
	gettimeofday(&t1, NULL);
	printf("opened=%d first_fd=%d last_fd=%d dtablesize=%ld open_ms=%ld\n", n,
	       n ? s[0] : -1, n ? s[n - 1] : -1, (long)dtablesize(),
	       (long)((t1.tv_sec - t0.tv_sec) * 1000 + (t1.tv_usec - t0.tv_usec) / 1000));
	return n;
}

static void
close_all(int n)
{
	while (n--)
		CloseSocket(s[n]);
}

static int
cmd_info(void)
{
	int f, k;

	printf("FD_SETSIZE=%d\n", FD_SETSIZE);
	printf("sysconf_OPEN_MAX=%ld\n", sysconf(_SC_OPEN_MAX));
	printf("dtablesize=%ld\n", (long)dtablesize());
	/* posixc files and sockets: one numbering or two? */
	f = open("T:fd-probe.tmp", O_CREAT | O_WRONLY, 0644);
	k = socket(AF_INET, SOCK_DGRAM, 0);
	printf("posix_file_fd=%d socket_fd=%d\n", f, k);
	if (k >= 0)
		CloseSocket(k);
	if (f >= 0) {
		close(f);
		unlink("T:fd-probe.tmp");
	}
	return 0;
}

static int
cmd_select(void)
{
	/* a bitmap large enough for 4096 descriptors */
	static fd_mask big[MAXS / NFDBITS];
	struct sockaddr_in a;
	socklen_t al = sizeof(a);
	struct timeval tv = { 1, 0 };
	int n, u, r;

	n = open_until(70);		/* push our next number past 64 */
	u = socket(AF_INET, SOCK_DGRAM, 0);
	memset(&a, 0, sizeof(a));
	a.sin_family = AF_INET;
	a.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
	if (u < 0 || bind(u, (struct sockaddr *)&a, sizeof(a)) ||
	    getsockname(u, (struct sockaddr *)&a, &al) ||
	    sendto(u, "x", 1, 0, (struct sockaddr *)&a, sizeof(a)) != 1) {
		printf("select_setup_fail errno=%d\n", errno);
		close_all(n);
		return 1;
	}
	memset(big, 0, sizeof(big));
	big[u / NFDBITS] |= (fd_mask)1 << (u % NFDBITS);
	r = WaitSelect(u + 1, (fd_set *)big, NULL, NULL, &tv, NULL);
	printf("select_fd=%d waitselect=%d readable=%d errno=%d\n", u, r,
	       !!(big[u / NFDBITS] & ((fd_mask)1 << (u % NFDBITS))), r < 0 ? errno : 0);
	CloseSocket(u);
	close_all(n);
	return !(r == 1);
}

int
main(int argc, char **argv)
{
	int n;

	if (argc < 2)
		return 2;
	if (!strcmp(argv[1], "info"))
		return cmd_info();
	if (!strcmp(argv[1], "open") && argc > 2) {
		n = open_until(atoi(argv[2]));
		close_all(n);
		printf("closed=%d dtablesize_after=%ld\n", n, (long)dtablesize());
		return 0;
	}
	if (!strcmp(argv[1], "select"))
		return cmd_select();
	if (!strcmp(argv[1], "hold") && argc > 3) {
		n = open_until(atoi(argv[2]));
		fflush(stdout);
		Delay(atoi(argv[3]) * 50);
		close_all(n);
		printf("released=%d\n", n);
		return 0;
	}
	return 2;
}
