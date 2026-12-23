/*
 * lws_aros_send.h - send() for lws' TCP connections on AROS, which takes
 * "the stack is short of buffers" for "not now" (lws-aros-send.c).
 */
#ifndef LWS_AROS_SEND_H
#define LWS_AROS_SEND_H

#include <sys/types.h>

void lws_aros_send_init(int fd);
/* once it is connected; others: how many descriptors the context has already */
void lws_aros_send_connected(int fd, unsigned int others);
ssize_t lws_aros_send(int fd, const void *buf, size_t len, int flags);

#endif
