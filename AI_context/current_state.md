# Current state — 2026-12-15

Direction approved: comprehensive libwebsockets port for AROS, static link library and native Exec shared library, original API, upstream contribution objective. Express scope W0–W3; W3 is the owner review checkpoint.

W0 in progress on branch `w0-lws-port` (worktree `~/aros-websockets-w0-claude`, registered). libwebsockets v5.1.0 builds as a static library for hosted x86_64 against the SDK mbedTLS 3.6.7, upstream examples link, and a WS loopback echo test passes in hosted AROS (100–2000 messages, 16 B–64 KiB). See [W0 evidence](research/W0-evidence.md). Not yet: TLS runtime, independent peer, m68k, shared library, conformance. No gate complete.

Blockers recorded in the [roadmap](../docs/roadmap.md#known-aros-defects-to-fix-later): AROS mbedTLS is client-only (no TLS server, ALPN), its SDK header does not match the archives, and its net object defines SocketBase. Fixes are AROS changes that need owner authorization.

Cross-thread `lws_cancel_service()` works through an Exec signal wake (it failed 0/20 with the unix pipe). Every AROS defect found is in the roadmap, marked verified or suspected.

Next: independent peer over TAP, TLS client run, the 64-descriptor limit, async DNS source, m68k build.
