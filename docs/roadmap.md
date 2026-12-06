# Research roadmap

| Gate | Scope |
|---|---|
| W0 | Audit AROS/Amiga ports, pin candidates, licenses, dependencies, compile and measure minimal builds |
| W1 | Portable framing and message state, unit tests, fuzzing and malformed input |
| W2 | HTTP upgrade and WS client, independent server interoperability |
| W3 | WS server, independent clients and bounded concurrent connections |
| W4 | Native library prototype, ownership, cancellation, task death and resource measurements |
| W5 | Optional WSS both roles, verified TLS and entropy gates |
| W6 | Autobahn, security review, hosted/m68k validation, API/ABI review |
| W7 | Optional consumer integration, examples and SDK |

Ordering is provisional; W0 may select an existing implementation rather than rewrite it. No gate is complete. OpenCode pilot proceeds separately using existing oc_ws; this project must not delay it.

## Execution refinements (2026-12-06)

Based on Codex's static review of b20daaf, not new runtime evidence: compare minimal Wslay and libwebsockets builds before choosing an HTTP upgrade implementation; curl remains an independent client reference. Bring cooperative ownership/cancellation and Exec wait experiments into W0/W2/W3, before W4. Separate standalone listener from optional externally upgraded connection adoption (including already-read bytes). Test upgrade/frame coalescing, bounded headers and deadlines. Distribute fuzzing, sanitizers, Autobahn subsets and pressure tests across W1–W4; W6 consolidates results. Split W5 into client identity/trust and server credentials/admission/Origin policy, hosted first; m68k secure runtime has its own entropy/performance gate. Public ABI requires working native client/server and two consumers with distinct needs; compare static and private resident builds. No OpenCode or MCP delivery dependency.
