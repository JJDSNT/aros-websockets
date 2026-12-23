/*
 * lws-mqtt ADDRESS PORT NAME PASSWORD [CA_FILE] - MQTT client for
 * port/tests/run-mqtt.sh, against an independent broker.
 *
 * Subscribes aros/q0, aros/q1 and aros/q2 with QoS 0, 1 and 2, and host/# with
 * QoS 2. Publishes COUNT patterned messages of SIZE bytes to each aros/qN with
 * QoS N, in parts of up to 1000 bytes, and checks its own copy of each: content,
 * order, and exactly once (at least once for QoS 1). Also waits for the COUNT
 * messages the broker's own tool sends to host/N, N the QoS. Then stays idle for
 * twice the keep-alive time: the broker drops a client that sends no ping. lws
 * pings by the connection's idle policy, not by keep_alive, so set both. CA_FILE: TLS,
 * verified for host NAME "peer.test".
 */
#include <libwebsockets.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define COUNT 20
#define SIZE 5000
#define KEEPALIVE 10

static const lws_retry_bo_t idle_policy = {
	.secs_since_valid_ping = KEEPALIVE / 2,
	.secs_since_valid_hangup = KEEPALIVE + 5
};

static lws_usec_t idle_until;
static int done, bad, established, acks, own[3], own_n[3], host_n[3], differ;

static lws_mqtt_topic_elem_t topics[] = {
	{ "aros/q0", QOS0, 0 }, { "aros/q1", QOS1, 0 }, { "aros/q2", QOS2, 0 },
	{ "host/#", QOS2, 0 }
};
static lws_mqtt_subscribe_param_t sub = { 4, topics, 0 };

struct pss {
	int		subscribed, waiting, n;	/* n: messages acknowledged */
	size_t		pos;
};

static unsigned char
pattern(int n, size_t i)
{
	return (unsigned char)(n * 31 + (int)(i % 251) * 7);
}

static void
check_over(struct lws *wsi)
{
	if (acks == 3 * COUNT && own_n[0] == COUNT && own_n[1] >= COUNT &&
	    own_n[2] == COUNT && host_n[0] == COUNT && host_n[1] >= COUNT &&
	    host_n[2] == COUNT && !idle_until)
		idle_until = lws_now_usecs() + 2 * KEEPALIVE * LWS_US_PER_SEC;
}

static int
cb(struct lws *wsi, enum lws_callback_reasons reason, void *user, void *in, size_t len)
{
	static unsigned char buf[LWS_PRE + 1000];
	lws_mqtt_publish_param_t pub, *rx;
	struct pss *p = user;
	char topic[16];
	size_t chunk, i;
	int q;

	switch (reason) {
	case LWS_CALLBACK_CLIENT_CONNECTION_ERROR:
		printf("refused: %s\n", in ? (char *)in : "?");
		done = bad = 1;
		break;
	case LWS_CALLBACK_MQTT_CLIENT_CLOSED:
		if (!done) {
			printf("closed early\n");
			done = bad = 1;
		}
		break;
	case LWS_CALLBACK_MQTT_CLIENT_ESTABLISHED:
		established = 1;
		lws_callback_on_writable(wsi);
		break;
	case LWS_CALLBACK_MQTT_SUBSCRIBED:
		p->subscribed = 2;
		printf("subscribed\n");
		fflush(stdout);
		lws_callback_on_writable(wsi);
		break;
	case LWS_CALLBACK_MQTT_CLIENT_WRITEABLE:
		if (!p->subscribed) {
			p->subscribed = 1;
			return lws_mqtt_client_send_subcribe(wsi, &sub) ? -1 : 0;
		}
		if (p->subscribed < 2 || p->waiting || p->n == 3 * COUNT)
			break;
		q = p->n % 3;
		memset(&pub, 0, sizeof pub);
		lws_snprintf(topic, sizeof topic, "aros/q%d", q);
		pub.topic = topic;
		pub.topic_len = 7;
		pub.qos = (lws_mqtt_qos_levels_t)q;
		pub.payload_len = SIZE;
		chunk = SIZE - p->pos;
		if (chunk > 1000)
			chunk = 1000;
		for (i = 0; i < chunk; i++)
			buf[LWS_PRE + i] = pattern(p->n / 3, p->pos + i);
		p->pos += chunk;
		if (p->pos == SIZE)
			p->waiting = 1;
		if (lws_mqtt_client_send_publish(wsi, &pub, buf + LWS_PRE,
						 (uint32_t)chunk, p->pos == SIZE))
			return -1;
		if (!p->waiting)
			lws_callback_on_writable(wsi);
		break;
	case LWS_CALLBACK_MQTT_ACK:
		acks++;
		p->n++;
		p->pos = 0;
		p->waiting = 0;
		lws_callback_on_writable(wsi);
		check_over(wsi);
		break;
	case LWS_CALLBACK_MQTT_RESEND:
		printf("resend asked\n");
		done = bad = 1;
		break;
	case LWS_CALLBACK_MQTT_CLIENT_RX:
		rx = in;
		if (rx->topic_len == 6 && !memcmp(rx->topic, "host/", 5)) {
			q = rx->topic[5] - '0';
			if (q >= 0 && q < 3 && rx->payload_pos + len == rx->payload_len)
				host_n[q]++;
		} else if (rx->topic_len == 7 && !memcmp(rx->topic, "aros/q", 6)) {
			q = rx->topic[6] - '0';
			if (q < 0 || q > 2)
				break;
			for (i = 0; i < len; i++)
				if (((const unsigned char *)rx->payload)[i] !=
				    pattern(own_n[q], rx->payload_pos + i))
					differ++;
			own[q] += (int)len;
			if (rx->payload_pos + len == rx->payload_len)
				own_n[q]++;
		}
		check_over(wsi);
		break;
	default:
		break;
	}
	return 0;
}

static const struct lws_protocols protocols[] = {
	{ "mqtt", cb, sizeof(struct pss), 0, 0, NULL, 0 },
	LWS_PROTOCOL_LIST_TERM
};

int
main(int argc, const char **argv)
{
	lws_mqtt_client_connect_param_t cp;
	struct lws_context_creation_info info;
	struct lws_client_connect_info ci;
	struct lws_context *cx;
	lws_usec_t start, until;

	if (argc < 5)
		return 2;
	lws_set_log_level(LLL_ERR | LLL_WARN, NULL);
	memset(&info, 0, sizeof info);
	info.port = CONTEXT_PORT_NO_LISTEN;
	info.protocols = protocols;
	if (argc > 5) {
		info.options = LWS_SERVER_OPTION_DO_SSL_GLOBAL_INIT;
		info.client_ssl_ca_filepath = argv[5];
	}
	if (!(cx = lws_create_context(&info)))
		return 1;
	memset(&cp, 0, sizeof cp);
	cp.client_id = "lws-aros";
	cp.keep_alive = KEEPALIVE;
	cp.clean_start = 1;
	cp.client_id_nofree = cp.username_nofree = cp.password_nofree = 1;
	cp.username = argv[3];
	cp.password = argv[4];
	cp.will_param.topic = "aros/will";
	cp.will_param.message = "gone";
	memset(&ci, 0, sizeof ci);
	ci.mqtt_cp = &cp;
	ci.retry_and_idle_policy = &idle_policy;
	ci.context = cx;
	ci.address = argv[1];
	ci.port = atoi(argv[2]);
	ci.host = "peer.test";
	ci.protocol = "mqtt";
	ci.method = "MQTT";
	ci.alpn = "mqtt";
	ci.ssl_connection = argc > 5 ? LCCSCF_USE_SSL : 0;
	start = lws_now_usecs();
	until = start + 40 * LWS_US_PER_SEC;
	if (!lws_client_connect_via_info(&ci))
		done = bad = 1;
	while (!done && lws_now_usecs() < until && lws_service(cx, 0) >= 0)
		if (idle_until && lws_now_usecs() > idle_until)
			done = 1;
	if (!done || differ)
		bad = 1;
	printf("result=%s established=%d acks=%d own=%d/%d/%d host=%d/%d/%d differ=%d ms=%d\n",
	       bad ? "fail" : "ok", established, acks, own_n[0], own_n[1], own_n[2],
	       host_n[0], host_n[1], host_n[2], differ, (int)((lws_now_usecs() - start) / 1000));
	lws_context_destroy(cx);
	return bad;
}
