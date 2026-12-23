/*
 * tls-mem CERT KEY CA - a TLS handshake between two mbedTLS ends in memory,
 * without lws or a network: does the profile's mbedTLS work on this target,
 * and how long does a handshake take. TLS 1.3 and 1.2.
 */
#include <libwebsockets.h>
#include <mbedtls/ssl.h>
#include <mbedtls/entropy.h>
#include <mbedtls/ctr_drbg.h>
#include <mbedtls/x509_crt.h>
#include <mbedtls/pk.h>
#include <psa/crypto.h>
#include <stdio.h>
#include <string.h>

struct pipe { unsigned char b[40000]; size_t in, out; };
struct end { struct pipe *rx, *tx; };

static int
tx(void *c, const unsigned char *b, size_t n)
{
	struct pipe *p = ((struct end *)c)->tx;

	if (n > sizeof p->b - p->in)
		return MBEDTLS_ERR_SSL_WANT_WRITE;
	memcpy(p->b + p->in, b, n);
	p->in += n;
	return (int)n;
}

static int
rx(void *c, unsigned char *b, size_t n)
{
	struct pipe *p = ((struct end *)c)->rx;

	if (p->in == p->out)
		return MBEDTLS_ERR_SSL_WANT_READ;
	if (n > p->in - p->out)
		n = p->in - p->out;
	memcpy(b, p->b + p->out, n);
	p->out += n;
	if (p->in == p->out)
		p->in = p->out = 0;
	return (int)n;
}

static mbedtls_entropy_context ent;
static mbedtls_ctr_drbg_context rng;
static mbedtls_x509_crt cert, ca;
static mbedtls_pk_context key;

static int
handshake(int version)
{
	static struct pipe ab, ba;
	struct end e[2] = { { &ba, &ab }, { &ab, &ba } };
	mbedtls_ssl_config conf[2];
	mbedtls_ssl_context ssl[2];
	int n, r[2] = { 1, 1 }, step = 0;
	lws_usec_t t0 = lws_now_usecs(), spent[2] = { 0, 0 }, t;
	unsigned char got[16] = "";

	memset(&ab, 0, sizeof ab);
	memset(&ba, 0, sizeof ba);
	for (n = 0; n < 2; n++) {
		mbedtls_ssl_config_init(&conf[n]);
		mbedtls_ssl_init(&ssl[n]);
		mbedtls_ssl_config_defaults(&conf[n], n ? MBEDTLS_SSL_IS_SERVER : MBEDTLS_SSL_IS_CLIENT,
					    MBEDTLS_SSL_TRANSPORT_STREAM, MBEDTLS_SSL_PRESET_DEFAULT);
		mbedtls_ssl_conf_rng(&conf[n], mbedtls_ctr_drbg_random, &rng);
		mbedtls_ssl_conf_min_tls_version(&conf[n], version);
		mbedtls_ssl_conf_max_tls_version(&conf[n], version);
		if (n)
			mbedtls_ssl_conf_own_cert(&conf[n], &cert, &key);
		else
			mbedtls_ssl_conf_ca_chain(&conf[n], &ca, NULL);
		if (mbedtls_ssl_setup(&ssl[n], &conf[n]))
			return 1;
		mbedtls_ssl_set_bio(&ssl[n], &e[n], tx, rx, NULL);
	}
	mbedtls_ssl_set_hostname(&ssl[0], "peer.test");
	while ((r[0] || r[1]) && step++ < 200)
		for (n = 0; n < 2; n++) {
			if (!r[n])
				continue;
			t = lws_now_usecs();
			r[n] = mbedtls_ssl_handshake(&ssl[n]);
			spent[n] += lws_now_usecs() - t;
			if (r[n] && r[n] != MBEDTLS_ERR_SSL_WANT_READ &&
			    r[n] != MBEDTLS_ERR_SSL_WANT_WRITE) {
				printf("FAIL %x: %s handshake -0x%x\n", version, n ? "server" : "client", -r[n]);
				return 1;
			}
		}
	n = mbedtls_ssl_write(&ssl[0], (const unsigned char *)"ping", 4) == 4 &&
	    mbedtls_ssl_read(&ssl[1], got, sizeof got) == 4 && !memcmp(got, "ping", 4);
	printf("%s %s %s: %lu ms (client %lu, server %lu)\n", n ? "ok" : "FAIL",
	       mbedtls_ssl_get_version(&ssl[0]), mbedtls_ssl_get_ciphersuite(&ssl[0]),
	       (unsigned long)((lws_now_usecs() - t0) / 1000),
	       (unsigned long)(spent[0] / 1000), (unsigned long)(spent[1] / 1000));
	fflush(stdout);
	for (n = 0; n < 2; n++) {
		mbedtls_ssl_free(&ssl[n]);
		mbedtls_ssl_config_free(&conf[n]);
	}
	return n ? 0 : 1;
}

int
main(int argc, char **argv)
{
	int r;
	lws_usec_t t0 = lws_now_usecs();

	if (argc < 4)
		return 2;
	setvbuf(stdout, NULL, _IONBF, 0);
	mbedtls_entropy_init(&ent);
	mbedtls_ctr_drbg_init(&rng);
	mbedtls_x509_crt_init(&cert);
	mbedtls_x509_crt_init(&ca);
	mbedtls_pk_init(&key);
	r = mbedtls_ctr_drbg_seed(&rng, mbedtls_entropy_func, &ent, NULL, 0);
	printf("seed %d at %lu ms\n", r, (unsigned long)((lws_now_usecs() - t0) / 1000));
	r = (int)psa_crypto_init();
	printf("psa %d at %lu ms\n", r, (unsigned long)((lws_now_usecs() - t0) / 1000));
	r = mbedtls_x509_crt_parse_file(&cert, argv[1]);
	printf("cert -0x%x at %lu ms\n", -r, (unsigned long)((lws_now_usecs() - t0) / 1000));
	r = mbedtls_pk_parse_keyfile(&key, argv[2], NULL, mbedtls_ctr_drbg_random, &rng);
	printf("key -0x%x at %lu ms\n", -r, (unsigned long)((lws_now_usecs() - t0) / 1000));
	r = mbedtls_x509_crt_parse_file(&ca, argv[3]);
	printf("ca -0x%x at %lu ms\n", -r, (unsigned long)((lws_now_usecs() - t0) / 1000));
	fflush(stdout);
	r = handshake(MBEDTLS_SSL_VERSION_TLS1_3);
	r |= handshake(MBEDTLS_SSL_VERSION_TLS1_2);
	printf("result=%s\n", r ? "fail" : "ok");
	return r;
}
