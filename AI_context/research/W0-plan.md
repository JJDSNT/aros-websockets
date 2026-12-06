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
