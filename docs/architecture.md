# Architecture

Preferred deliverable: a native websocket.library, subject to measured feasibility. Portable C protocol core, separate HTTP upgrade, framing/message state machine, transport I/O and optional TLS backend. Client and server roles; text and binary messages. Use bsdsocket.library over AROSTCP; no stack modifications anticipated. Support external I/O adapters where justified.

Native integration must evaluate Exec task ownership, signals, bounded queues, partial I/O, deadlines, cancellation, backpressure, teardown and task death. Never invoke arbitrary consumer code under internal locks. Establish buffer ownership and response lifetime before API design. No mandatory daemon, MCP, agents or TLS dependency for plaintext server operation. Client masking and handshake randomness require adequate entropy even for WS. WSS requires verified TLS, certificate policy and entropy; fail closed, no downgrade.

Target hosted x86_64 first, then m68k and other AROS architectures (i386, ARM subject to toolchain/runtime availability). Measure code, stack, heap and latency; avoid paying for unused roles. TLS reuse from aros-mcp is research only: do not depend on MCP or duplicate its TLS port without evaluation. No stable ABI until independent tests and native evidence.


## Shared TLS direction

The central [shared TLS infrastructure research](https://github.com/JJDSNT/aros-mcp/blob/main/AI_context/research/shared-tls-infrastructure.md) evaluates existing AROS Ports, AmiSSL/OpenSSL and generalization of mcptls.library. Prefer a common maintained TLS backend and reusable native integration over private duplicate ports. TLS remains optional; no dependency on MCP, no backend or ABI commitment, and no new TLS repository. Existing project priorities remain unchanged.
