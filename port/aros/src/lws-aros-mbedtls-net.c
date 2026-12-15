/*
 * mbedtls_net_init() for libwebsockets on AROS.
 *
 * lws drives its own sockets and only calls mbedtls_net_init() to mark the
 * context unused. The AROS SDK libmbedtls.a implements it in
 * mbedtls_net_aros.o, which also *defines* SocketBase (and lazily opens
 * bsdsocket.library without registering errno). Linking that object
 * collides with libnet.a's autoinit, the standard way a program opens
 * bsdsocket.library and registers its errno. Providing the function here,
 * ahead of libmbedtls.a, keeps mbedtls_net_aros.o out of the link.
 */
#include <mbedtls/net_sockets.h>

void
mbedtls_net_init(mbedtls_net_context *ctx)
{
	ctx->fd = -1;
}
