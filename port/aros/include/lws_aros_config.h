/*
 * lws_aros_config.h - forced first include for building libwebsockets on AROS
 * (-include on the compile line), in the style of AROS workbench/libs/libssh.
 *
 * Networking is bsdsocket.library (AROSTCP) through the inline bindings;
 * __CONFIG_ROADSHOW__ (compile line) exposes getaddrinfo, inet_ntop and
 * inet_pton. A bsdsocket base belongs to the task that opened it, so every
 * socket call resolves its base through __lws_aros_SocketBase(); the default
 * (src/lws-aros-net.c) returns the program's global SocketBase and a program
 * serving from several tasks can override it.
 */
#ifndef LWS_AROS_CONFIG_H
#define LWS_AROS_CONFIG_H

#include <sys/types.h>
#include <sys/time.h>
#include <sys/socket.h>
#include <endian.h>

/* The profile port/build-mbedtls.sh builds the mbedTLS archives with */
#define MBEDTLS_CONFIG_FILE "lws_mbedtls_config.h"

struct Library;
struct Library *__lws_aros_SocketBase(void);
#define SocketBase (__lws_aros_SocketBase())

/* Not declared by AROS <net/if.h>; src/lws-aros-net.c (miami.library) */
unsigned int if_nametoindex(const char *ifname);

/* AROSTCP's sockaddr is BSD's, with sa_len: SIOCGIFCONF entries vary in size */
#define LWS_HAVE_STRUCT_SOCKADDR_SA_LEN

/* src/lws-aros-path.c */
void lws_aros_path_clean(char *path);

/* src/lws-aros-fdlimit.c */
unsigned int lws_aros_fd_limit(unsigned int threads, unsigned int own);

#include <proto/bsdsocket.h>
#include <lws_aros_send.h>

/*
 * lws' ioctl() calls are all on sockets. Through posixc's ioctl(),
 * AROSTCP answers only FIONBIO and FIONREAD and gives EINVAL to the interface
 * requests (AT-M06 in the aros-mdns AROSTCP roadmap), which getifaddrs.c takes for "buffer too small" until memory runs
 * out.
 */
#include <sys/ioctl.h>
#define ioctl(fd, req, arg) IoctlSocket(fd, req, (char *)(arg))

#endif
