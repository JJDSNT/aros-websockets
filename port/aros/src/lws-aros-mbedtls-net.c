/*
 * mbedtls_net_init() for libwebsockets on AROS.
 *
 * lws drives its own sockets and only calls mbedtls_net_init() to mark the
 * context unused. The AROS port implements it in mbedtls_net_aros.c, which
 * also *defines* SocketBase and so shadows libnet.a's autoinit
 * (AROS-MBEDTLS-1); port/build-mbedtls.sh leaves that file out, and this
 * one function stands in for it.
 */
#include <mbedtls/net_sockets.h>
#include <mbedtls_profile.h>

/* lws links only with the mbedTLS archives it was built for */
MBEDTLS_PROFILE_REQUIRE;

void
mbedtls_net_init(mbedtls_net_context *ctx)
{
	ctx->fd = -1;
}
