# W0 research plan

| Group | Scope | Required evidence |
|---|---|---|
| W0-A | AROS/AmigaOS/MorphOS inventory | Source/package links, revisions, licenses, ABI and roles; distinguish absence of evidence from absence |
| W0-B | Wslay, libwebsockets, curl, native alternatives | Pinned source audit, dependency/configuration matrix, client/server coverage |
| W0-C | HTTP upgrade and socket integration | Existing HTTP infrastructure, partial I/O, external upgrade adapters, proxy/subprotocol scope |
| W0-D | Native lifecycle | Ownership, Exec tasks/signals, cancellation, bounded queues, task death and API alternatives |
| W0-E | Security and shared TLS | RFC requirements, entropy availability, verified TLS, link to central TLS research; no duplicate port |
| W0-F | Portability and cost | Minimal reproducible candidate builds, hosted/m68k text/heap/stack/latency; record unavailable targets |
| W0-G | Consolidation | Evidence matrix, proposed ADR, risks, next gates and test plan |

All groups pending. Earlier candidate research is preliminary. No ABI freeze, production code or conformance claim. Evaluate Autobahn, fuzzing and CI feasibility during W0; implement infrastructure after candidate decision.

## Comparative experiment requirements

Use identical SDK, flags where applicable, workload and resource limits; record differences. Pin Wslay 0e7d106 and libwebsockets 2d6624f as review leads, resolve full revisions and current curl baseline. Measure loaded text, stack, reserved and peak heap, per-connection cost and slow-peer latency; distinguish cross-build from runtime. Audit Wslay event queue limits in both directions, streaming semantics, big-endian and 64-bit lengths; consider frame-only API if event policy fails. Compare minimal libwebsockets without ancillary protocols and its Exec wait integration. Native framing is last resort. Demonstrate socket ownership, buffer transfer, cancellation and cooperative teardown early. Record forced task removal separately. Check entropy readiness for WS client masks/keys, not just resource presence. No public ABI or candidate selection without evidence.
