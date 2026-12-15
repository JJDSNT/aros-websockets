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

## Known AROS defects to fix later

Found during W0 (2026-12-15) in the AROS mbedTLS port (`workbench/libs/mbedtls`, AROS `37ec9a91d0`, hosted-x86_64 pair `2026-12-12-37ec9a91d0-image`). Each fix is a change to the AROS repository and needs owner authorization; the port carries the listed workaround until then. Fixing them belongs to the shared mbedTLS initiative; rows marked Express block W2 acceptance.

| Id | Defect | Effect | Port workaround | Blocks |
|---|---|---|---|---|
| AROS-MBEDTLS-1 | `mbedtls_net_aros.c` defines `struct Library *SocketBase` instead of declaring it, and `mbedtls_net_init()` lazily opens bsdsocket.library without registering errno | Any program that links `libmbedtls.a` and `libnet.a` (the standard bsdsocket autoinit) fails with a multiple definition of `SocketBase`; without libnet, socket errno never reaches the program's `errno` | `port/aros/src/lws-aros-mbedtls-net.c` supplies `mbedtls_net_init()` so the AROS object stays out of the link | consumers that use mbedTLS's own net layer |
| AROS-MBEDTLS-2 | The SDK installs upstream's default `mbedtls_config.h`, while `libmbedtls.a`, `libmbedx509.a` and `libmbedcrypto.a` are built with `mbedtls_aros_config.h`, which is not installed | Consumers compile against a different configuration from the archives they link: unresolved symbols at best, mismatched structure layouts at worst | verbatim copy in `port/aros/include/mbedtls_aros_config.h`, selected with `MBEDTLS_CONFIG_FILE` | all mbedTLS consumers |
| AROS-MBEDTLS-3 | `mbedtls_aros_config.h` is client-only: no `MBEDTLS_SSL_SRV_C`, `MBEDTLS_SSL_ALPN`, `MBEDTLS_FS_IO`, `MBEDTLS_THREADING_C`, `MBEDTLS_CIPHER_MODE_CFB` or session tickets | No TLS server, so no WSS/HTTPS server; no HTTP/2 over TLS (ALPN); TLS state is not thread-safe | file loading through lws' own reader; ALPN and CFB disabled at compile time; TLS server unavailable | Express: W2 HTTPS and WSS server |
| AROS-MBEDTLS-4 | Upstream mbedTLS lacks the QUIC transport API that libwebsockets' HTTP/3 needs (warmcat's patched mbedTLS provides it) | No HTTP/3/QUIC with the AROS mbedTLS | `LWS_WITH_HTTP3=OFF` | W4 |
