/*
 * lws_aros.h - what a program can set in libwebsockets on AROS, beyond the
 * upstream API. Provisional, as the rest of this SDK.
 */
#ifndef LWS_AROS_H
#define LWS_AROS_H

#ifdef __cplusplus
extern "C" {
#endif

/*
 * How much unsent data a connection may hold in the network stack (SO_SNDBUF).
 *
 * The first `connections` descriptors of a context keep the stack's own size,
 * and connections made after them get `bytes`. bytes = 0 leaves every
 * connection with the stack's size. A connection never gets less than four of
 * its TCP segments, which matters on the loopback (16 KB each). Applies to connections made after the
 * call, in all contexts of the program; normally called before
 * lws_create_context(). The defaults and what they cost: README-AROS.md.
 */
void lws_aros_set_send_buffer(unsigned int connections, unsigned int bytes);

#ifdef __cplusplus
}
#endif

#endif
