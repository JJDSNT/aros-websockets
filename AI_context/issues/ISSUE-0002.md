---
id: ISSUE-0002
status: done
priority: high
blockers: []
---
# W1 — portable adaptation, static library, SDK and upstream examples

Authorized by the owner on 2026-12-15. Branch `w1-static-sdk`, hosted x86_64.

## Progress — 2026-12-15

- [x] SDK staging tree from `port/build-aros.sh` (`.work/sdk-x86_64`): headers, `libwebsockets.a` with the port layer inside, `poll.h`, `mbedtls_aros_config.h`, relocatable pkg-config and CMake config, LICENSE, `README-AROS.md`, `BUILD-INFO.txt`.
- [x] Consumer check: lws-peer, lws-loopback and lws-cancel build against the SDK with only `-I`/`-L`, no warnings.
- [x] `libwebsockets.h` selects `mbedtls_aros_config.h` on AROS (consumers see the library's TLS structures).
- [x] Upstream minimal examples and api-tests through lws' own CMake (`LWS_WITHOUT_TESTAPPS=OFF`, `LWS_WITH_MINIMAL_EXAMPLES=ON`): 177 executables build. 7 fail on POSIX AROS lacks: `fork`, `socketpair`, `mkdirat`, `mkdtemp`, termios.
- [x] Build fixes: no `-pthread` on AROS (AROS-TOOL-2, patch); `CMAKE_DL_LIBS` cleared (`port/cmake/aros-project.cmake`).
- [x] Warning classification: 27 warnings, mostly from AROS headers and prototypes (unsigned `tv_sec` against signed 32-bit `time_t`, `htonl`, `int` lengths in bsdsocket, CMSG macros). Fixes would belong in AROS; not patched in lws.

## Progress: 2026-12-23

Evidence: [W1-evidence.md](../research/W1-evidence.md). Branch `w1-mbedtls-port`.

- [x] mbedTLS: the existing AROS port, unchanged, built with a client and server profile; protections tested both ways ([evaluation](../research/W1-mbedtls-profile.md)).
- [x] Upstream api-tests in the guest: 136 pass, 6 fail with known causes, 54 not run.
- [x] Test runner: no longer copies the repository, survives a stalled test, translates host paths.
- [x] Served files: two ways out of a mount closed (`:` in a URL, letter case past a password).
- [x] Cookie jar and cache, interface listing.
- [x] Default for `fd_limit_per_thread`, from free memory.
- [x] Memory: per context and connection, no leak found in lws.
- [x] m68k: builds; WebSocket, WSS and 40 upstream tests run big-endian with a test-only seed.
- [x] Accepted by the owner on 2026-12-23 for hosted x86_64. The six remaining failures are accepted as classified; m68k qualification stays open and does not block W2.

Open, not needed for W1:

- [ ] An entropy source on m68k: without one lws refuses to start there.
- [ ] TLS speed on 68k (27 s a handshake): measure 68020 code.
- [ ] The rest of the api-tests on m68k; the 45 script-driven tests.
- [ ] Directory watch through `StartNotify()`, so that renewed certificates are noticed.
- [ ] After W1: evaluate offering AROS the multi-profile build, as an independent contribution.

## Owner notes

- W2 TLS server: also evaluate the AROS contrib mbedTLS as reference or alternative; the adaptation may stay within this project (roadmap note).

- W1 descriptor limit: prefer an adaptive default for `fd_limit_per_thread` based on available memory at context creation, accounting for per-descriptor allocation costs, effective AROS TCP/IP/socket limits and sensible lower and upper bounds. Preserve explicit application configuration and upstream API semantics. Review existing lws sizing mechanisms before adding port-specific logic; avoid duplication. Qualify the default across representative memory budgets (including low-memory targets when a qualified pair is available). Exact sizing formula and bounds remain to be evaluated; this is an owner design note, not a completed implementation.
