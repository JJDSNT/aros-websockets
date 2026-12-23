---
id: ISSUE-0003
status: done
priority: high
blockers: []
---
# W2: HTTP, SSE, WebSocket and MQTT qualification

Authorized by the owner on 2026-12-23. Hosted x86_64. Everything is checked against an independent peer, not lws against itself.

## Acceptance

- [x] HTTP and HTTPS server: HTTP/1.1 and HTTP/2, files, ranges and conditional requests, POST, concurrent clients, large bodies intact.
- [x] HTTP and HTTPS client: the same against another server; redirects, wrong name and wrong CA refused.
- [x] SSE server: events in order, a client that goes away, several at once.
- [x] WS and WSS: the Autobahn conformance suite, client and server (over WS; WSS with `run-net.sh`). One failure, 2.10, where lws does what the RFC allows; 13.7 was corrected.
- [x] MQTT client, plain and TLS: QoS 0, 1 and 2, against an independent broker.
- [x] Limits and failure: slow and stalled peers, disconnection in mid-transfer, memory after load without endless growth or leak (criterion revised by the owner).
- [x] Evidence write-up: [W2-evidence.md](../research/W2-evidence.md).
- [x] Accepted by the owner on 2026-12-23 for hosted x86_64, with the documented limits and open items.

Acceptance follows the [qualification principle](../../docs/qualification.md) (owner, 2026-12-23): upstream defects proven at the same revision are recorded in the [register](../../docs/upstream-defects.md) and do not block.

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
- **Base changed to `9710f89f8a` with the owner's authorization**, requalified with no regression: [W2-baseline.md](../research/W2-baseline.md). Patch numbers above are those of the old base.
- The compressed messages that were sometimes corrupted: lws put its own ping into them. An upstream defect (LWS-1), corrected by port patch 0002; Autobahn group 12 passes.
- Limits, slow readers and memory qualified; upstream defects LWS-2, 3, 4 and 6 corrected (patches 0003 to 0005). Patch 0006 works around AROSTCP's buffer pool. The owner froze it on 2026-12-23: it goes when the stack is corrected (AT-M07, AT-P02 and AT-P03 in the AROSTCP roadmap).
- Residual failure of `ws-server-examples` under overload: present without patch 0006, origin undetermined, documented and not blocking by the owner's criteria.
- **Accepted and closed on 2026-12-23.** What stays open is in the [roadmap](../../docs/roadmap.md#open-after-w2-owner-decision-2026-12-23). Neither W3 nor AT-M07 in AROSTCP is authorized to start.
