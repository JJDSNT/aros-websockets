# AROS WebSockets — libwebsockets port

Native AROS port of [libwebsockets](https://github.com/warmcat/libwebsockets), providing reusable HTTP, WebSocket, SSE, MQTT and secure networking capabilities for general AROS applications.

Decision (2026-12-14): port upstream comprehensively, preserving its API and license notices, rather than develop a separate WebSocket or HTTP engine. Deliver both a static link library (libwebsockets.a) and a native Exec shared library (provisional name libwebsockets.library), with SDK headers and examples. Aim for upstream AROS inclusion.

No implementation, build or stable ABI exists yet. Portability and actual benefits will be qualified during development. Consolidation of shared mbedTLS infrastructure follows this port; use existing TLS facilities initially.

- [Architecture](docs/architecture.md)
- [Roadmap](docs/roadmap.md)
- [Research and decision](docs/research.md)
- [Conformance](docs/conformance.md)
- [Integration](docs/integration.md)

Independent of MCP, Agents and Sapience; no mandatory consumer migration.

**WebSockets Express:** W0–W3, with W3 as the explicit first functional delivery boundary. W4–W6 remain the full roadmap continuation. See [roadmap](docs/roadmap.md).
