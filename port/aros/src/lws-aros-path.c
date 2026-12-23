/*
 * Paths on AROS. AmigaDOS reads some of what lws builds from a mount's origin
 * and a URL in another way than Unix:
 *   - an empty component means the parent directory, so "www//x" is beside
 *     www, not in it (unless the program is linked with -nix);
 *   - "NAME:" anywhere at the start of the name selects a volume;
 *   - names are found whatever their case.
 * lws' file server calls lws_aros_path_clean() on every path it opens,
 * refuses ':' in a URL, and compares canonical paths, as on windows and macOS
 * (LWS_PLAT_FS_FOLDS_NAMES).
 */
#include <limits.h>
#include <stdlib.h>
#include <string.h>

/*
 * In place: drop empty and "." components, so that the path means the same
 * with and without -nix. A single leading '/' keeps the meaning it has in the
 * program.
 */
void
lws_aros_path_clean(char *path)
{
	const char *in = path;
	char *out = path;

	while (*in) {
		int start = out == path || out[-1] == '/' || out[-1] == ':';

		if (start && in[0] == '.' && (in[1] == '/' || !in[1])) {
			in += in[1] ? 2 : 1;
			while (*in == '/')
				in++;
			continue;
		}
		if (*in == '/' && start && out != path) {
			in++;
			continue;
		}
		*out++ = *in++;
	}
	*out = '\0';
}

/* 0 and the file or directory's own absolute name in buf, or nonzero */
int
lws_plat_path_canonical(const char *path, char *buf, size_t len)
{
	char in[PATH_MAX], p[PATH_MAX];
	size_t n = strlen(path);

	if (n >= sizeof(in))
		return 1;
	memcpy(in, path, n + 1);
	lws_aros_path_clean(in);

	/* the current directory is "" to AmigaDOS and "." with -nix */
	if (!realpath(in, p) && (in[0] || !realpath(".", p)))
		return 1;

	n = strlen(p);
	if (n >= len)
		return 1;
	memcpy(buf, p, n + 1);

	return 0;
}
