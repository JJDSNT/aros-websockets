/*
 * slow-local PORT PATH FILE http|https CLIENTS... - slow-many.py inside AROS:
 * CLIENTS connections at once to 127.0.0.1 that read nothing for 3 s, then all
 * there is. Every one has to get the whole of FILE. Both ends of a loopback
 * connection share AROSTCP's one pool of buffers, and its segments are 16 KB.
 */
#include <sys/types.h>
#include <sys/socket.h>
#include <sys/ioctl.h>
#include <netinet/in.h>
#include <proto/bsdsocket.h>
#include <bsdsocket/socketbasetags.h>
#include <proto/dos.h>
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <libwebsockets.h>	/* selects the mbedTLS profile of the archives */
#include <mbedtls/ssl.h>
#include <mbedtls/entropy.h>
#include <mbedtls/ctr_drbg.h>
#include <psa/crypto.h>

#define MOST 128
enum { NONE, ASK, READ, WHOLE, CUT, WRONG, LATE, REFUSED };
static const char *const names[] = { "", "", "", "whole", "cut", "WRONG DATA", "timeout", "refused" };

static struct conn {
	int fd, state, body;
	size_t got;
	char head[1024];
	size_t hlen;
	mbedtls_ssl_context ssl;
} conns[MOST];
static int tls;

static int
out(void *p, const unsigned char *b, size_t n)
{
	int r = send(((struct conn *)p)->fd, (void *)b, n, 0);

	if (r < 0)
		return errno == EWOULDBLOCK || errno == ENOBUFS ? MBEDTLS_ERR_SSL_WANT_WRITE : -1;
	return r;
}

static int
in(void *p, unsigned char *b, size_t n)
{
	int r = recv(((struct conn *)p)->fd, b, n, 0);

	if (r < 0)
		return errno == EWOULDBLOCK ? MBEDTLS_ERR_SSL_WANT_READ : -1;
	return r;
}

static int
wants(int r)
{
	return r == MBEDTLS_ERR_SSL_WANT_READ || r == MBEDTLS_ERR_SSL_WANT_WRITE ||
	       r == MBEDTLS_ERR_SSL_RECEIVED_NEW_SESSION_TICKET;
}

static double
now(void)
{
	struct timespec t;

	clock_gettime(CLOCK_MONOTONIC, &t);
	return t.tv_sec + t.tv_nsec / 1e9;
}

int
main(int argc, char **argv)
{
	static unsigned char want[1000000], buf[16384];
	mbedtls_ssl_config conf;
	mbedtls_entropy_context ent;
	mbedtls_ctr_drbg_context rng;
	struct sockaddr_in sa;
	size_t size, k;
	char ask[200];
	int a, i, n, r, bad = 0, step, left, why = 0;
	long on = 1;
	FILE *f = fopen(argv[3], "rb");

	setvbuf(stdout, NULL, _IONBF, 0);
	if (!f || !(size = fread(want, 1, sizeof want, f)))
		return 2;
	fclose(f);
	tls = !strcmp(argv[4], "https");
	mbedtls_ssl_config_init(&conf);
	mbedtls_entropy_init(&ent);
	mbedtls_ctr_drbg_init(&rng);
	if (tls && (psa_crypto_init() ||
	    mbedtls_ctr_drbg_seed(&rng, mbedtls_entropy_func, &ent, NULL, 0) ||
	    mbedtls_ssl_config_defaults(&conf, MBEDTLS_SSL_IS_CLIENT,
			MBEDTLS_SSL_TRANSPORT_STREAM, MBEDTLS_SSL_PRESET_DEFAULT)))
		return 3;
	mbedtls_ssl_conf_rng(&conf, mbedtls_ctr_drbg_random, &rng);
	mbedtls_ssl_conf_authmode(&conf, MBEDTLS_SSL_VERIFY_NONE);	/* contents are what counts here */
	SocketBaseTags(SBTM_SETVAL(SBTC_DTABLESIZE), 256, TAG_DONE);
	memset(&sa, 0, sizeof sa);
	sa.sin_len = sizeof sa;
	sa.sin_family = AF_INET;
	sa.sin_port = htons(atoi(argv[1]));
	sa.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
	snprintf(ask, sizeof ask, "GET %s HTTP/1.1\r\nHost: x\r\nConnection: close\r\n\r\n", argv[2]);
	for (a = 5; a < argc; a++) {
		int count[8] = { 0 };
		double t = now(), first = 0;

		n = atoi(argv[a]);
		for (i = 0; i < n && i < MOST; i++) {
			struct conn *c = &conns[i];

			memset(c, 0, sizeof *c);
			c->state = ASK;
			c->fd = socket(AF_INET, SOCK_STREAM, 0);
			if (c->fd < 0 || connect(c->fd, (struct sockaddr *)&sa, sizeof sa)) {
				c->state = REFUSED;
				continue;
			}
			IoctlSocket(c->fd, FIONBIO, (char *)&on);
			if (tls) {
				mbedtls_ssl_init(&c->ssl);
				mbedtls_ssl_setup(&c->ssl, &conf);
				mbedtls_ssl_set_hostname(&c->ssl, NULL);
				mbedtls_ssl_set_bio(&c->ssl, c, out, in, NULL);
				/* one at a time: mbedTLS has room for the keys of
				 * 32 client handshakes in a program */
				while ((r = mbedtls_ssl_handshake(&c->ssl)) && wants(r) && now() - t < 45)
					Delay(1);
				c->state = r ? REFUSED : ASK;
				why = r ? r : why;
			}
		}
		do {
			step = left = 0;
			for (i = 0; i < n; i++) {
				struct conn *c = &conns[i];

				if (c->state == ASK) {
					r = tls ? mbedtls_ssl_write(&c->ssl, (unsigned char *)ask, strlen(ask)) :
						  out(c, (unsigned char *)ask, strlen(ask));
					if (r > 0)
						c->state = READ;
					else if (!wants(r))
						c->state = REFUSED;
					step++;
				}
				if (c->state == ASK)
					left++;
				if (c->state != READ)
					continue;
				left++;
				if (!first)
					continue;	/* nobody reads yet */
				r = tls ? mbedtls_ssl_read(&c->ssl, buf, sizeof buf) : in(c, buf, sizeof buf);
				if (r < 0 && wants(r))
					continue;
				step++;
				if (r <= 0) {
					c->state = c->got == size ? WHOLE : CUT;
					continue;
				}
				for (k = 0; k < (size_t)r && !c->body; k++) {
					if (c->hlen < sizeof c->head)
						c->head[c->hlen++] = buf[k];
					c->body = c->hlen >= 4 && !memcmp(c->head + c->hlen - 4, "\r\n\r\n", 4);
				}
				if (c->got + r - k > size || memcmp(buf + k, want + c->got, r - k))
					c->state = WRONG;
				c->got += r - k;
			}
			if (!first) {
				for (i = 0; i < n && conns[i].state >= READ; i++)
					;
				if (i == n) {
					if (!tls) {	/* what the next one gets */
						int fd = socket(AF_INET, SOCK_STREAM, 0);
						static const char q[] = "GET /stat HTTP/1.1\r\nHost: x\r\nConnection: close\r\n\r\n";
						char *at = NULL;

						memset(buf, 0, sizeof buf);
						if (!connect(fd, (struct sockaddr *)&sa, sizeof sa) &&
						    send(fd, (void *)q, sizeof q - 1, 0) > 0)
							for (k = 0; k < 1000 && (r = recv(fd, buf + k, 1000 - k, 0)) > 0; k += r)
								;
						at = strstr((char *)buf, "sndbuf=");
						printf("%.14s ", at ? at : "sndbuf=?");
						CloseSocket(fd);
					}
					Delay(150);
					first = now();
					step = 1;
				}
			}
			if (!step || !first)
				Delay(1);
		} while (left && now() - t < 45);
		for (i = 0; i < n; i++) {
			if (conns[i].state < WHOLE)
				conns[i].state = LATE;
			count[conns[i].state]++;
			if (tls)
				mbedtls_ssl_free(&conns[i].ssl);
			if (conns[i].fd >= 0)
				CloseSocket(conns[i].fd);
		}
		printf("%s%d local clients:", tls ? "" : "| ", n);
		for (i = WHOLE; i <= REFUSED; i++)
			if (count[i])
				printf(" %s=%d", names[i], count[i]);
		printf(" %d ms%s", (int)((now() - t) * 1000), why ? "" : "\n");
		if (why)
			printf(" (handshake -0x%x)\n", -why);
		bad += n - count[WHOLE];
		Delay(50);
	}
	printf("result=%s bad=%d\n", bad ? "fail" : "ok", bad);
	return !!bad;
}
