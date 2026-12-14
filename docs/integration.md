# Optional integration

The upstream libwebsockets API, delivered as static and native shared AROS libraries, is intended for general applications. Application protocols, authorization and message semantics remain consumer responsibilities.

Potential consumers: [aros-mcp](https://github.com/JJDSNT/aros-mcp) (HTTP and WS/WSS), [aros-agents](https://github.com/JJDSNT/aros-agents) (HTTP/SSE and AG-UI), [aros-inference](https://github.com/JJDSNT/aros-inference) (remote clients and servers), Flow, Passarela, OpenCode4Aros and IoT integrations. MQTT client support does not replace Matter or an MQTT broker.

After qualification, evaluate actual migration benefits, including mcpattach footprint and duplicate crypto. No consumer rebuild, migration or external repository change is required for port acceptance. Existing transports remain until replacements are qualified. No mandatory Sapience dependency.
