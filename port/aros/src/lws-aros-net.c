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
