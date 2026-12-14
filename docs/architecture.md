# Architecture

The selected engine is upstream libwebsockets, not a new protocol implementation. Preserve upstream API semantics and minimize portable-source patches; isolate AROS adaptation and retain upstream notices. Aim for comprehensive upstream feature coverage, recording dependencies, unsupported features and evidence rather than silently narrowing scope.

Deliver libwebsockets.a for conventional linking and a native Exec shared library (provisional libwebsockets.library), with coherent SDK headers, link stubs and examples. Native integration may require ABI glue; do not invent a replacement protocol API. No API/ABI freeze until explicit approval.

Use bsdsocket.library over AROSTCP. Adapt event loop, partial I/O, deadlines, cancellation, backpressure and teardown to Exec. Audit mutable globals, per-task socket bases, callbacks, context ownership, concurrent consumers, initialization, open/close/expunge and abnormal task exit. Share code, not application state. No arbitrary callbacks under internal locks. No mandatory daemon or MCP/Agents dependency.

Use existing TLS facilities initially; plaintext must remain usable without TLS. Verify entropy, identity, trust and credentials; fail closed. Shared mbedTLS consolidation is the next separate infrastructure initiative, not a prerequisite to starting this port. See [historical shared TLS research](https://github.com/JJDSNT/aros-mcp/blob/main/AI_context/research/shared-tls-infrastructure.md).

Qualify hosted x86_64 first, then other available AROS targets, including m68k. Record architecture-specific limitations without abandoning comprehensive source-port scope. Measure actual code sharing, memory, stack, throughput and lifecycle costs.
