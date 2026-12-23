---
id: ISSUE-0003
status: in-progress
priority: high
blockers: []
---
# W2: HTTP, SSE, WebSocket and MQTT qualification

Authorized by the owner on 2026-12-23. Hosted x86_64. Everything is checked against an independent peer, not lws against itself.

## Acceptance

- [ ] HTTP and HTTPS server: HTTP/1.1 and HTTP/2, files, ranges and conditional requests, POST, concurrent clients, large bodies intact.
- [ ] HTTP and HTTPS client: the same against another server; redirects, wrong name and wrong CA refused.
- [ ] SSE server: events in order, a client that goes away, several at once.
- [ ] WS and WSS: the Autobahn conformance suite, client and server, or an equivalent if it cannot be run here.
- [ ] MQTT client, plain and TLS: QoS 0, 1 and 2, against an independent broker.
- [ ] Limits and failure: slow and stalled peers, disconnection in mid-transfer, memory back after load.
- [ ] Evidence write-up (W2-evidence.md).

m68k runs are complementary: they need a test-only seed.
