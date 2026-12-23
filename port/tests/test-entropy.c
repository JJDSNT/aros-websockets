/*
 * TEST PROGRAMS ONLY: random bytes from the file SYS:C/test-seed, which the
 * host fills from /dev/urandom for one run. Never link this into anything
 * that is delivered.
 *
 * The emulated Amiga has no entropy source, and the library rightly refuses to
 * create a context there. This lets protocol code run on a big-endian system
 * all the same; it says nothing about random numbers on m68k.
 */
#include <errno.h>
#include <fcntl.h>
#include <stddef.h>
#include <unistd.h>

int
getentropy(void *buf, size_t len)
{
	static int fd = -1;

	if (fd < 0)
		fd = open("SYS:C/test-seed", O_RDONLY);
	if (fd >= 0 && read(fd, buf, len) == (ssize_t)len)
		return 0;
	errno = EIO;	/* used up: never repeat bytes */
	return -1;
}

int
mbedtls_hardware_poll(void *data, unsigned char *out, size_t len, size_t *olen)
{
	(void)data;
	*olen = 0;
	if (len > 256)
		len = 256;
	if (getentropy(out, len))
		return -0x003C;	/* MBEDTLS_ERR_ENTROPY_SOURCE_FAILED */
	*olen = len;
	return 0;
}
