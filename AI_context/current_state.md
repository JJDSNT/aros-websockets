# Current state: 2026-12-23

Direction approved: comprehensive libwebsockets port for AROS, static link library and native Exec shared library, original API, upstream contribution objective. Express scope W0–W3; W3 is the owner review checkpoint.

## W0 — accepted 2026-12-15 (hosted x86_64)

[ISSUE-0001](issues/ISSUE-0001.md) is accepted for hosted x86_64; [summary](research/W0-evidence.md) and [evidence index](research/w0-evidence/README.md).

- libwebsockets v5.1.0 builds as a static library against the SDK mbedTLS 3.6.7 (`port/build-aros.sh`); the upstream examples link. A variant with MQTT and 11 other options also builds.
- In hosted AROS: WS loopback, cross-thread `lws_cancel_service()` (Exec signal wake), WS both ways and WSS client (verified chain and name, wrong name and wrong CA refused) against an independent Python peer, up to 1000 simultaneous connections (~9.3 KiB each).
- No 64-descriptor cap in the port. lws' own ceiling of 2560 descriptor numbers is lifted with `fd_limit_per_thread`.
- Shared-library audit for W3: 27 mutable globals listed.

**Pending, outside the acceptance: W0 qualification on m68k.** Built and partly run on 2026-12-23; see W1.

## W2: accepted 2026-12-23 (hosted x86_64)

**Next: nothing is authorized.** W3 and AT-M07 in AROSTCP each wait for the owner. The [regression strategy](../docs/qualification.md#regression-strategy-owner-2026-12-23) applies from here on.

[ISSUE-0003](issues/ISSUE-0003.md), [W2-evidence.md](research/W2-evidence.md).

- Base since 2026-12-23: `v5.1-stable` at `9710f89f8a`, requalified with no regression ([change of base](research/W2-baseline.md)).
- Acceptance follows the owner's [qualification principle](../docs/qualification.md); upstream defects are in the [register](../docs/upstream-defects.md).
- Patch 0006 (AROSTCP workaround) is frozen by the owner. First structural front afterwards: AT-M07 in the [AROSTCP roadmap](https://github.com/JJDSNT/aros-mdns/blob/main/docs/arostcp/roadmap.md), not authorized to start.
- Open and documented: a residual failure of undetermined origin, LWS-5, the m68k remainder and the endianness audit.

## W1: accepted 2026-12-23 (hosted x86_64)

[ISSUE-0002](issues/ISSUE-0002.md), [W1-evidence.md](research/W1-evidence.md) for results and limits, [W1-mbedtls-profile.md](research/W1-mbedtls-profile.md) for the mbedTLS evaluation. What stays open is listed in the [roadmap](../docs/roadmap.md#open-after-w1-not-blocking-w2-owner-decision-2026-12-23).

- TLS client and server from the existing AROS mbedTLS port, with a profile of our own and nothing changed in AROS.
- On m68k the library builds and its protocol code runs big-endian, but only with a test-only seed: the emulated Amiga has no entropy source and lws refuses to start without one.

`~/aros-websockets` is the only working directory since 2026-12-22 (registered in `~/aros-sdk/WORKSPACES.md`). Builds and runs are in its ignored `.work/`.

Carried for later gates: socket I/O from several tasks and abnormal task exit; native shared library (W3).

Every AROS defect found (verified, suspected or refuted) is in the [roadmap](../docs/roadmap.md#known-aros-defects-to-fix-later). Fixes are AROS changes that need owner authorization; none is being worked on.

## Related repositories

aros-mcp runner work is closed (`0fc8661` on aros-mcp `origin/main`, guests as overlays). Documented there and still open: the m68k runner has not been run since the change, and `AROS_HOST_TAP=1` still copies the image as an explicit fallback. aros-mcp's local `main` diverges from `origin/main` and was left untouched.
