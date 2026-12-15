# Current state — 2026-12-15

Direction approved: comprehensive libwebsockets port for AROS, static link library and native Exec shared library, original API, upstream contribution objective. Express scope W0–W3; W3 is the owner review checkpoint.

W0 in progress (worktree `~/aros-websockets-w0-claude`, merged to `main` step by step). Hosted x86_64, static library ([W0 evidence](research/W0-evidence.md)):

- libwebsockets v5.1.0 builds against the SDK mbedTLS 3.6.7; upstream examples link (`port/build-aros.sh`).
- Runtime in hosted AROS: WS loopback echo (16 B–64 KiB), cross-thread `lws_cancel_service()` through an Exec signal wake.
- Interoperability with an independent peer (Python websockets 17.4) over a private tap, both directions; **WSS client** with chain and name verification; wrong name and wrong CA refused (`port/tests/run-net.sh`).
- Guests are always overlays of the pair image (`port/run-aros.sh`).

Not yet: TLS server (blocked by AROS-MBEDTLS-3), Autobahn conformance, HTTP/SSE/MQTT checks, socket I/O from several tasks, more than 64 descriptors, m68k, the shared library. No gate complete.

Every AROS defect found (verified or suspected) is in the [roadmap](../docs/roadmap.md#known-aros-defects-to-fix-later). Fixes are AROS changes that need owner authorization.

Outside this repository, reported only: aros-mcp `tests/aros/run_hosted.py` still copies the whole image per run (`cp -a`), against POLICY section 6. It was not changed, because it is an external repository and needs owner authorization.

Next: Autobahn testsuite against the AROS client and server, HTTP client/server and SSE checks, MQTT client, then the 64-descriptor limit and m68k.
