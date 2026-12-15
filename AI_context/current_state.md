# Current state — 2026-12-15

Direction approved: comprehensive libwebsockets port for AROS, static link library and native Exec shared library, original API, upstream contribution objective. Express scope W0–W3; W3 is the owner review checkpoint.

W0 complete, waiting for owner acceptance; W1 not started (worktree `~/aros-websockets-w0-claude`, merged to `main` step by step). Hosted x86_64, static library ([W0 evidence](research/W0-evidence.md)):

- libwebsockets v5.1.0 builds against the SDK mbedTLS 3.6.7; upstream examples link (`port/build-aros.sh`).
- Runtime in hosted AROS: WS loopback echo (16 B–64 KiB), cross-thread `lws_cancel_service()` through an Exec signal wake.
- Interoperability with an independent peer (Python websockets 17.4) over a private tap, both directions; **WSS client** with chain and name verification; wrong name and wrong CA refused (`port/tests/run-net.sh`).
- Descriptors: no 64 cap in the port. Verified to 1000 simultaneous connections (~9.3 KiB each). lws' own ceiling of 2560 descriptor numbers (system-wide on AROS) is lifted with `fd_limit_per_thread`.
- Feature variant with MQTT, proxy, SOCKS5, CBOR, JOSE and others builds. Upstream MQTT client example links.
- Shared library audit for W3: 27 mutable globals (logging, allocator, TLS, scratch buffers).
- Guests are always overlays of the pair image (`port/run-aros.sh`).

Not yet: TLS server (blocked by AROS-MBEDTLS-3), Autobahn conformance, HTTP/SSE/MQTT runtime, socket I/O from several tasks, m68k (blocked: no qualified pair), the shared library.

Every AROS defect found (verified or suspected) is in the [roadmap](../docs/roadmap.md#known-aros-defects-to-fix-later). Fixes are AROS changes that need owner authorization.

Next, after owner authorization: W1.

aros-mcp runner work is closed (`0fc8661` on aros-mcp `origin/main`). Open there: the m68k runner has not been run since the change (no qualified m68k pair), and `AROS_HOST_TAP=1` still copies the image as an explicit fallback. Both are documented in aros-mcp `docs/test-benches.md`. aros-mcp's local `main` diverges from `origin/main` and was left untouched.
