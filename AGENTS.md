# Development instructions

Read AI_context/current_state.md, AI_context/README.md, docs/architecture.md and docs/roadmap.md. The owner selected comprehensive upstream libwebsockets porting on 2026-12-14, with static and native Exec shared deliverables. Do not restart Wslay-first selection or develop a separate HTTP/WS engine. Check existing AROS/contrib/Ports work, pin upstream, preserve API and licenses, minimize patches and qualify actual capabilities. Record reproducible evidence, limitations and resource costs. No implicit API/ABI freeze. Use existing TLS initially; shared mbedTLS consolidation follows separately. No external repository changes or consumer migration without authorization. Update issue and state records after each step. Implementation authorized by the owner on 2026-12-15. W0 accepted on 2026-12-15 for hosted x86_64 (m68k pending); W1 accepted on 2026-12-23 for hosted x86_64 (m68k open); W2 authorized and in progress (ISSUE-0003).

AROS toolchains, SDKs and working rules live in `~/aros-sdk` (own git repository). Follow `~/aros-sdk/POLICY.md` and `~/aros-sdk/WORKFLOW.md`; read and update `~/aros-sdk/WORKSPACES.md` before creating, switching, building in, testing with or deleting any AROS worktree, build, image or shared host resource. Work only in directories your agent owns. Boot test guests with `port/run-aros.sh` (overlay of the pair's image); never copy a reference image, including recipes found in superseded history.

## Endianness independence (required)

Follow the [shared endianness policy](https://github.com/JJDSNT/aros-sdk/blob/main/POLICY.md#7-endianness-independence). Design portable code for both little-endian and big-endian targets; never implicitly depend on host byte order. Use explicit format/protocol conversions at binary boundaries, preserving existing native ABI semantics. Do not infer big-endian runtime qualification from cross-compilation or host tests.

Priority retrospective audit: record a dedicated open work item in the existing tracker and integrate audit findings into the current development cycle without changing existing Express acceptance or reopening qualified milestones.

Audit focus: libwebsockets configuration and upstream endian detection; HTTP/WS framing, WebSocket extended lengths/masking, TLS, MQTT, optional protocols and dependency boundaries; AROS socket and native shared-library adaptations. Record exact revisions, configurations, findings, corrective actions, byte-vector/interoperability tests and actual LE/BE qualification or blockers. Preserve approved priorities and Express scope.
