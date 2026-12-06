# Optional integration

websocket.library is intended for general AROS applications, not an MCP-specific transport. Consumers own application protocol, authentication policy and message semantics.

- [aros-mcp](https://github.com/JJDSNT/aros-mcp): optional custom WS/WSS adapter preserving generic ingress/egress, bounded provider lifecycle and era semantics. HTTP, stdio and Exec remain independent.
- [aros-agents](https://github.com/JJDSNT/aros-agents): optional substrate for remote interfaces and interoperability, no mandatory runtime dependency.
- [OpenCode4Aros](https://github.com/Ashahell/Opencode4Aros): immediate client-MCP pilot uses existing oc_ws. A future generic library is an alternative, not a prerequisite. Ticket, location, catalog and session semantics remain outside websocket.library.

No external repository changes without agreement. No AROSTCP changes anticipated. Integration examples follow proven contracts, not premature public ABI commitments.
