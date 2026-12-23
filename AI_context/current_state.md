# Current state — 2026-12-22

Direction approved: comprehensive libwebsockets port for AROS, static link library and native Exec shared library, original API, upstream contribution objective. Express scope W0–W3; W3 is the owner review checkpoint.

## W0 — accepted 2026-12-15 (hosted x86_64)

[ISSUE-0001](issues/ISSUE-0001.md) is accepted for hosted x86_64; [summary](research/W0-evidence.md) and [evidence index](research/w0-evidence/README.md).

- libwebsockets v5.1.0 builds as a static library against the SDK mbedTLS 3.6.7 (`port/build-aros.sh`); the upstream examples link. A variant with MQTT and 11 other options also builds.
- In hosted AROS: WS loopback, cross-thread `lws_cancel_service()` (Exec signal wake), WS both ways and WSS client (verified chain and name, wrong name and wrong CA refused) against an independent Python peer, up to 1000 simultaneous connections (~9.3 KiB each).
- No 64-descriptor cap in the port. lws' own ceiling of 2560 descriptor numbers is lifted with `fd_limit_per_thread`.
- Shared-library audit for W3: 27 mutable globals listed.

**Pending, outside the acceptance: W0 qualification on m68k.** A qualified pair exists since 2026-12-22 (`~/aros-sdk/amiga-m68k/current`); the port has not been built with it yet.

## W1 — in progress (authorized 2026-12-15)

See [ISSUE-0002](issues/ISSUE-0002.md) for progress and open items. Resume there. The api-test run (`.work/runs/api-1`) stopped at a test that hung (see ISSUE-0002); it needs a per-test timeout and a rerun.

## W1 inputs recorded at W0 close

Resume from `main` in `~/aros-websockets`, the only working directory since 2026-12-22 (registered in `~/aros-sdk/WORKSPACES.md`). The hosted pair used so far (`37ec9a91d0`) was discarded: rebuild with `hosted-x86_64/current` and repeat the tests. Inputs already recorded for W1:

- Decide whether the port sets `fd_limit_per_thread` by default on AROS or only documents it (W0 evidence, Descriptors).
- Clear the 25 conversion warnings (own debt).
- Plan the m68k pair (pending W0 qualification).
- Package the static library, SDK headers and examples.

Carried for later gates: TLS server blocked by AROS-MBEDTLS-3 (blocks the Express W2 HTTPS and WSS server); Autobahn conformance, HTTP/SSE/MQTT runtime (W2); socket I/O from several tasks and abnormal task exit; native shared library (W3).

Every AROS defect found (verified, suspected or refuted) is in the [roadmap](../docs/roadmap.md#known-aros-defects-to-fix-later). Fixes are AROS changes that need owner authorization; none is being worked on.

## Related repositories

aros-mcp runner work is closed (`0fc8661` on aros-mcp `origin/main`, guests as overlays). Documented there and still open: the m68k runner has not been run since the change, and `AROS_HOST_TAP=1` still copies the image as an explicit fallback. aros-mcp's local `main` diverges from `origin/main` and was left untouched.
