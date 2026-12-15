---
id: ISSUE-0001
status: in-progress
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
- [ ] Dependency and feature matrix beyond the enabled defaults (MQTT, SSE, HTTP/2 runtime).
- [ ] m68k cross-build.
