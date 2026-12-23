/* file-probe - the POSIX file semantics lws relies on, without lws. One line
 * per check: "ok" or "DIFF" (from what POSIX and Linux do), with errno. */
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

static void
say(int good, const char *what)
{
	printf("%s %s errno=%d (%s)\n", good ? "ok  " : "DIFF", what, good ? 0 : errno,
	       good ? "" : strerror(errno));
	fflush(stdout);
	errno = 0;
}

static int
put(const char *name, int flags, const char *text)
{
	int fd = open(name, flags, 0600), r;

	if (fd < 0)
		return -1;
	r = write(fd, text, strlen(text)) == (ssize_t)strlen(text);
	close(fd);
	return r ? 0 : -1;
}

int
main(void)
{
	struct stat st;
	char b[64];
	int fd, fd2, n;

	unlink("p.txt"); unlink("p.tmp"); unlink("p.LCK"); errno = 0;
	fd = open("p.LCK", O_CREAT | O_EXCL, 0600);
	say(fd >= 0, "open(O_CREAT|O_EXCL), no access mode, new file");
	if (fd >= 0) close(fd);
	fd = open("p.LCK", O_CREAT | O_EXCL, 0600);
	say(fd < 0 && errno == EEXIST, "same again gives EEXIST");
	if (fd >= 0) close(fd);
	say(!unlink("p.LCK"), "unlink closed file");
	fd = open("p.txt", O_CREAT | O_RDONLY, 0600);
	say(fd >= 0, "open(O_CREAT|O_RDONLY) new file");
	if (fd >= 0) { n = (int)read(fd, b, 8); say(!n, "read of the empty file gives 0"); close(fd); }
	fd = open("p.txt", O_CREAT | O_RDONLY, 0600);
	say(fd >= 0, "open(O_CREAT|O_RDONLY) existing file");
	fd2 = open("p.tmp", O_CREAT | O_EXCL | O_WRONLY, 0600);
	say(fd2 >= 0, "open(O_CREAT|O_EXCL|O_WRONLY) new file");
	if (fd2 >= 0) { say(write(fd2, "new", 3) == 3, "write"); close(fd2); }
	say(!unlink("p.txt"), "unlink a file open for reading");
	if (fd >= 0) close(fd);
	say(!rename("p.tmp", "p.txt"), "rename onto a free or closed name");
	put("p.tmp", O_CREAT | O_WRONLY | O_TRUNC, "newer");
	say(!rename("p.tmp", "p.txt"), "rename onto an existing closed file");
	put("p.txt", O_CREAT | O_WRONLY | O_TRUNC, "0123456789");
	put("p.txt", O_CREAT | O_WRONLY | O_TRUNC, "abc");
	say(!stat("p.txt", &st) && st.st_size == 3, "O_TRUNC leaves only the new content");
	fd = open("p.txt", O_RDONLY);
	n = fd < 0 ? -1 : (int)read(fd, b, sizeof b);
	say(n == 3 && !memcmp(b, "abc", 3), "and it reads back");
	fd2 = open("p.txt", O_WRONLY | O_TRUNC, 0600);
	say(fd2 >= 0, "open for writing while open for reading");
	if (fd2 >= 0) close(fd2);
	if (fd >= 0) close(fd);
	unlink("p.lnk"); errno = 0;
	n = symlink("p.txt", "p.lnk");
	say(!n, "symlink");
	if (!n) { fd = open("p.lnk", O_RDONLY); say(fd >= 0, "open through a symlink"); if (fd >= 0) close(fd); unlink("p.lnk"); }
	n = fcntl(0, F_GETFL);
	say(n != -1, "fcntl(stdin, F_GETFL)");
	say(fcntl(0, F_SETFL, n | O_NONBLOCK) != -1, "fcntl(stdin, O_NONBLOCK)");
	unlink("p.txt");
	return 0;
}
