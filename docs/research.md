# Technology decision and research

Accepted direction, 2026-12-14: [libwebsockets](https://github.com/warmcat/libwebsockets) is the selected upstream engine. Its permissive MIT license, C implementation, modular design and broader HTTP/WS/MQTT capabilities make it preferable to building separate engines around a framing-only library.

Earlier Wslay-first research is superseded: [Wslay](https://github.com/tatsuhiro-t/wslay) remains a historical framing reference, and [libcurl](https://curl.se/libcurl/c/libcurl-ws.html) an interoperability/client reference. Neither is a competing implementation track. Do not reopen selection without a concrete blocker.

Check AROS main, contrib and Ports for existing work before importing; pin release, dependencies and licenses. Validate actual upstream feature matrix and backend requirements, including QUIC, rather than assume every feature works. Record reproducible builds, runtime tests, static/shared costs and limitations. No source import, build or benchmark has yet been performed.

The objective is general AROS infrastructure, not a Sapience-specific workaround. After qualification, assess benefits against actual needs and reconsider redundant private transport implementations separately.
