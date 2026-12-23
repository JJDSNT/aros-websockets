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
- [ ] HTTP and HTTPS client: the same against another server; redirects, wrong name and wrong CA refused.
- [x] SSE server: events in order, a client that goes away, several at once.
- [ ] WS and WSS: the Autobahn conformance suite, client and server, or an equivalent if it cannot be run here.
- [ ] MQTT client, plain and TLS: QoS 0, 1 and 2, against an independent broker.
- [ ] Limits and failure: slow and stalled peers, disconnection in mid-transfer, memory back after load.
- [ ] Evidence write-up (W2-evidence.md).

m68k runs are complementary: they need a test-only seed.

## Progress: 2026-12-23

- `port/tests/run-http.sh`: http and https server on AROS against curl 8.5 over a private tap, 46 of 46 ([results](../research/w2-evidence/http-server.txt)). HTTP/1.1, HTTPS and HTTP/2; 3 MB files, ranges, 304, 404, POST (also chunked), 20 clients at once, a slow reader, SSE in order and with a client that leaves; TLS 1.2 accepted, 1.1 refused. 7 to 8 MB/s in the hosted guest.
- The default build now has ranges and the MQTT client (`LWS_WITH_RANGES`, `LWS_ROLE_MQTT`), both off in upstream's default. WS and WSS checks repeated with it: pass. The upstream api-tests were not repeated with it yet.
- To look at: over HTTP/2, lws logs `lws_set_timeout: on immortal stream` for each SSE event. The events arrive. Not compared with Linux yet.
- Next: HTTP client, MQTT against an independent broker, Autobahn.
