# Port roadmap

Decision 2026-12-14: libwebsockets port is the priority; previous Wslay-first research and standalone websocket.library design are superseded. Both static and native shared deliverables are required.

| Gate | Scope |
|---|---|
| W0 | Check existing AROS/contrib/Ports for reusable work, pin upstream release, licenses, dependencies and build configuration; begin port directly |
| W1 | Portable source adaptation and static library, SDK and upstream examples |
| W2 | HTTP client/server, SSE, WS/WSS client/server and MQTT client qualification; existing TLS backend |
| W3 | Native Exec shared library, original API integration, SDK stubs, independent concurrent consumers and lifecycle |
| W4 | Broader upstream features, dependency and target qualification, including HTTP/2, HTTP/3/QUIC and other upstream capabilities where supported; explicit limitations |
| W5 | Security, interoperability, resource measurements and static/shared comparison; upstream contribution packaging |
| W6 | Final acceptance and benefit assessment against actual consumer needs |

Gates may overlap; no gate complete. No prolonged candidate-selection phase. Do not claim untested capabilities or freeze API/ABI implicitly. After the port, assess whether it pays off through actual coverage, maintenance savings and resource costs. Shared mbedTLS improvement follows as a separate initiative; consumer adoption is progressive and separately authorized.

## WebSockets Express — W0–W3

W3 is the explicit completion boundary of the first functional delivery. Express comprises W0, W1, W2 and W3, with both static and native Exec shared libraries, SDK and examples, qualified HTTP client/server, HTTPS, SSE, WS/WSS client/server and MQTT client, and independent concurrent consumers and lifecycle. Essential TLS validation, resource cleanup, error handling and interoperability evidence are required before Express acceptance; comprehensive W5 qualification remains later. Preserve upstream API and capabilities; do not artificially disable features merely because they are outside Express. Opportunistically qualify naturally available features without delaying W3. W4–W6 remain the full roadmap continuation, not Express prerequisites. No automatic consumer migration or upstream acceptance is implied. Stop at W3 for owner review before proceeding to W4; no gate is claimed complete by this planning decision.
