/*
 * Default per-task bsdsocket base lookup for libwebsockets on AROS: the
 * program's global SocketBase. Weak, so a program that runs lws contexts
 * from several tasks can supply its own.
 */
#include <exec/types.h>

#undef SocketBase
extern struct Library *SocketBase;

__attribute__((weak)) struct Library *
__lws_aros_SocketBase(void)
{
	return SocketBase;
}

/*
 * if_nametoindex() exists only as a miami.library vector on AROS (as in the
 * AROS libssh port); 0 ("no such interface") without it.
 */
#include <proto/exec.h>
#include <aros/libcall.h>

#define MIAMI_IF_NAMETOINDEX(base, name) \
	AROS_LC1(LONG, if_nametoindex, \
		 AROS_LCA(char *, (name), A0), \
		 struct Library *, (base), 46, Miami)

unsigned int
if_nametoindex(const char *ifname)
{
	struct Library *MiamiBase = OpenLibrary((CONST_STRPTR)"miami.library", 0);
	LONG idx = 0;

	if (MiamiBase) {
		idx = MIAMI_IF_NAMETOINDEX(MiamiBase, (char *)ifname);
		CloseLibrary(MiamiBase);
	}

	return (unsigned int)idx;
}
