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
