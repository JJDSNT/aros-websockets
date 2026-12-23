/*
 * lws_mbedtls_config.h - the mbedTLS profile libwebsockets needs on AROS:
 * TLS client and server.
 *
 * The base is the AROS port's own configuration, unchanged
 * (workbench/libs/mbedtls/mbedtls_aros_config.h); this file only adds to it.
 * port/build-mbedtls.sh builds the AROS port's sources with it. Everything
 * that includes mbedTLS headers and links those archives must use this file
 * as MBEDTLS_CONFIG_FILE; libwebsockets.h selects it on AROS.
 */
#ifndef LWS_MBEDTLS_CONFIG_H
#define LWS_MBEDTLS_CONFIG_H

#include "mbedtls_aros_config.h"

/* Server side, and what lws' server uses */
#define MBEDTLS_SSL_SRV_C
#define MBEDTLS_SSL_ALPN
#define MBEDTLS_SSL_CACHE_C
#define MBEDTLS_SSL_SESSION_TICKETS
#define MBEDTLS_SSL_TICKET_C

/* Protocol hardening and interoperability, on in upstream's default */
#define MBEDTLS_SSL_EXTENDED_MASTER_SECRET
#define MBEDTLS_SSL_ENCRYPT_THEN_MAC
#define MBEDTLS_SSL_MAX_FRAGMENT_LENGTH
#define MBEDTLS_SSL_TLS1_3_COMPATIBILITY_MODE
#define MBEDTLS_SSL_TLS1_3_KEY_EXCHANGE_MODE_PSK_ENABLED
#define MBEDTLS_SSL_TLS1_3_KEY_EXCHANGE_MODE_PSK_EPHEMERAL_ENABLED

/* DTLS (lws_gendtls) */
#define MBEDTLS_SSL_PROTO_DTLS
#define MBEDTLS_SSL_DTLS_ANTI_REPLAY
#define MBEDTLS_SSL_DTLS_HELLO_VERIFY
#define MBEDTLS_SSL_DTLS_CLIENT_PORT_REUSE
#define MBEDTLS_SSL_DTLS_SRTP
#define MBEDTLS_SSL_COOKIE_C
#define MBEDTLS_SSL_DTLS_CONNECTION_ID
#define MBEDTLS_SSL_DTLS_CONNECTION_ID_COMPAT 0

/* Certificates and keys: files, CRLs, requests, self-signed creation */
#define MBEDTLS_FS_IO
#define MBEDTLS_X509_CRL_PARSE_C
#define MBEDTLS_X509_CSR_PARSE_C
#define MBEDTLS_X509_CREATE_C
#define MBEDTLS_X509_CRT_WRITE_C
#define MBEDTLS_X509_CSR_WRITE_C
#define MBEDTLS_PKCS5_C
#define MBEDTLS_PKCS12_C

/* Cipher modes and key wrapping behind lws_genaes and JOSE */
#define MBEDTLS_CIPHER_MODE_CFB
#define MBEDTLS_CIPHER_MODE_OFB
#define MBEDTLS_CIPHER_MODE_XTS
#define MBEDTLS_NIST_KW_C

/* Faster NIST curves: about the whole cost of a handshake on m68k */
#define MBEDTLS_ECP_NIST_OPTIM

/* mbedTLS' own locks around its global state (PSA slots, RNG), so that TLS
 * may run on more than one task */
#define MBEDTLS_THREADING_C
#define MBEDTLS_THREADING_PTHREAD

#endif
