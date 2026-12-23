# Conformance and security

What counts for or against the port is set in the [qualification principle](qualification.md).

Initial baseline: [RFC 6455](https://www.rfc-editor.org/rfc/rfc6455), HTTP/1.1 upgrade over TCP. Review errata and applicable updates; HTTP/2 extended CONNECT is outside the initial baseline but remains within the comprehensive upstream port scope. Independent test candidate: [Autobahn Testsuite](https://github.com/crossbario/autobahn-testsuite). Pin suite version and report client/server cases, exclusions and failures separately.

Validate handshake, subprotocol selection, masking direction and fresh unpredictable client keys, fragmentation, UTF-8, lengths/overflow, control frames, ping/pong and close. Bound resources and exercise partial I/O, slow peers, concurrency, backpressure, cancellation, task death and reconnect. Fuzz parser and state transitions; use host sanitizers and native measurements. No automatic application message replay.

WSS requires verified peer identity and trust chain on clients, server certificate/key handling, deadlines and adequate entropy. Fail closed without downgrade. Origin and authentication policy belong to the application boundary; WebSocket is not authorization. Compression and other extensions require separate negotiation and tests. No conformance claim yet.

## Comprehensive port qualification

The WebSocket baseline above is one part of the selected libwebsockets port. Also qualify upstream HTTP client/server, incremental SSE, MQTT client, TLS and other enabled upstream features against independent peers. Record backend requirements and unqualified capabilities explicitly. Test static and native shared SDK consumers, concurrent contexts, isolation, library lifecycle and actual memory costs. No conformance claim until measured.
