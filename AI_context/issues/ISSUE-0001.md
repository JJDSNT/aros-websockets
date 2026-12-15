---
id: ISSUE-0001
status: accepted
priority: high
blockers: []
---
# W0 — libwebsockets port preparation

Selected engine: upstream libwebsockets. Follow [W0 plan](../research/W0-plan.md). Acceptance: existing AROS/contrib/Ports inventory, pinned upstream release and licenses, dependency and feature matrix, reproducible initial build configuration, AROS adaptation notes and explicit blockers. Proceed directly toward static and native shared deliverables; no candidate-selection gate. Distinguish cross-build from runtime evidence. No implicit API/ABI freeze or external repository changes. Implementation begins when owner resumes work.

## Express delivery boundary

Coordinate W0–W3 as WebSockets Express, with W3 as the formal first functional delivery cutoff. Apply the Express acceptance criteria in docs/roadmap.md, preserve the comprehensive upstream port scope and defer W4–W6 to subsequent owner review. No mandatory consumer migration.

## Progress — 2026-12-15

Owner resumed work and authorized proceeding. [Evidence](../research/W0-evidence.md).

- [x] Existing AROS main/contrib/ports inventory: no libwebsockets; mbedTLS 3.6.7, libnet, libpthread in the SDK.
- [x] Pinned upstream: v5.1.0 `5f39aa48`, licenses recorded.
- [x] Reproducible initial build configuration: `port/build-aros.sh`, hosted x86_64 static library, upstream examples link.
- [x] AROS adaptation notes: compat layer and upstream patch documented.
- [x] Explicit blockers: AROS mbedTLS defects in the roadmap; open items in the evidence.
- [x] First runtime evidence (beyond W0): WS loopback echo in hosted AROS, 4 workloads.
- [x] Dependency and feature matrix: default build and a variant with MQTT and 11 other options build. MQTT, SSE and HTTP/2 runtime move to W2.
- [x] Interoperability with an independent peer, and the WSS client with verification (beyond W0).
- [x] Descriptor limit: the 64 cap of the shim removed and verified to 1000 simultaneous connections; lws' own 2560 ceiling measured and lifted with `fd_limit_per_thread`.
- [x] Early shared-library audit: mutable globals and per-task bsdsocket base listed for W3.
- [ ] m68k cross-build: **blocked**, no qualified m68k pair or image in `~/aros-sdk`. Carried to W1 as an explicit blocker.

## Closure — 2026-12-15

W0 acceptance criteria met on hosted x86_64. Closure report: [W0 evidence](../research/W0-evidence.md), evidence index [w0-evidence/README.md](../research/w0-evidence/README.md).

## Acceptance — 2026-12-15

The owner accepted the W0 closure, scoped to **hosted x86_64** (pair `2026-12-12-37ec9a91d0-image`, AROS `37ec9a91d0`, GCC 10.5.0). Explicitly pending, and not covered by this acceptance: **W0 qualification on m68k**, blocked until a qualified m68k pair and image exist in `~/aros-sdk`. W1 starts only when the owner authorizes it.
