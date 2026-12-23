---
id: ISSUE-0003
status: in-progress
priority: high
blockers: []
---
# W2: HTTP, SSE, WebSocket and MQTT qualification

Authorized by the owner on 2026-12-23. Hosted x86_64. Everything is checked against an independent peer, not lws against itself.

## Acceptance

- [x] HTTP and HTTPS server: HTTP/1.1 and HTTP/2, files, ranges and conditional requests, POST, concurrent clients, large bodies intact.
- [x] HTTP and HTTPS client: the same against another server; redirects, wrong name and wrong CA refused.
- [x] SSE server: events in order, a client that goes away, several at once.
- [ ] WS and WSS: the Autobahn conformance suite, client and server, or an equivalent if it cannot be run here.
- [x] MQTT client, plain and TLS: QoS 0, 1 and 2, against an independent broker.
- [ ] Limits and failure: slow and stalled peers, disconnection in mid-transfer, memory back after load.
- [ ] Evidence write-up (W2-evidence.md).

m68k runs are complementary: they need a test-only seed.

## Progress: 2026-12-23

- `port/tests/run-http.sh`: http and https server on AROS against curl 8.5 over a private tap, 46 of 46 ([results](../research/w2-evidence/http-server.txt)). HTTP/1.1, HTTPS and HTTP/2; 3 MB files, ranges, 304, 404, POST (also chunked), 20 clients at once, a slow reader, SSE in order and with a client that leaves; TLS 1.2 accepted, 1.1 refused. 7 to 8 MB/s in the hosted guest.
- The default build now has ranges and the MQTT client (`LWS_WITH_RANGES`, `LWS_ROLE_MQTT`), both off in upstream's default. WS and WSS checks repeated with it: pass. The upstream api-tests were not repeated with it yet.
- `port/tests/run-http-client.sh`: http, https and h2 client on AROS against nginx 1.24 and a server that misbehaves on purpose. v5.1.0 with patches 0002 and 0003: 48 of 49; the h2 redirect loop has no limit (thousands of requests), also on Linux.
- `port/tests/run-mqtt.sh`: MQTT client against Mosquitto 2.0, plain and TLS: QoS 0, 1 and 2 both ways, exactly once, checked by an independent subscriber; wrong password and CA refused; idle connection kept.
- `port/tests/run-autobahn.sh`: Autobahn, client and server, groups 1 to 7, 9 and 10: the only failures, 2.10 and 7.5.1, and the close remarks on the server also occur with lws on Linux.
- Upstream api-tests with ranges and MQTT, before extensions were turned on: 145 pass, the same 6 fail as in W1.
- Three upstream defects of v5.1.0, all reproduced on Linux and all fixed in its `v5.1-stable` branch: inflated data lost in large compressed messages (patch 0002), an https to http redirect followed over h2 (patch 0003), and the h2 redirect loop. So is the `on immortal stream` log for each SSE event.
- `v5.1-stable` at `9710f89f8a` evaluated on AROS: port patch 0001 applies unchanged; http client 49 of 49 ([results](../research/w2-evidence/http-client-stable.txt)), http server 46 of 46 ([results](../research/w2-evidence/http-server-stable.txt)), MQTT, WS and WSS pass. The api-tests are running. Moving to it is the owner's decision.
- Open: compressed 128 KB messages sent in several fragments are sometimes corrupted (Autobahn 12.2.10 and 12.2.15 to 12.2.18). Also on Linux with `v5.1-stable`, so not from the port. Whether it is lws or the way `lws-echo.c` sends is not known yet. Groups 12.3 to 13 have to be judged again after that.
