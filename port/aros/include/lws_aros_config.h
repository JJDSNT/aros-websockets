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

struct Library;
struct Library *__lws_aros_SocketBase(void);
#define SocketBase (__lws_aros_SocketBase())

#include <proto/bsdsocket.h>

#endif
