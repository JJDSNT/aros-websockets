---
id: ISSUE-0002
status: in-progress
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
- [ ] Runtime of the 98 upstream api-tests on AROS. Run `api-1` passed the first 3 (`base32`, `cache-blob`, `api-test-network`). The 4th, `lws-api-test-client-final-callback`, hung with no output until the guest timeout (1500 s), so the rest did not run. Next: a per-test timeout in the guest, so that one hang does not stop the run. Then investigate this test on AROS against a Linux control.
- [ ] `port/tests/run-ctest-aros.py`: 13 tests have `.` as working directory. The runner then copies this whole repository, `.work/runs` included, into the stage of the batch, without end. Run `ct2` stopped on this and left 17.8 GB, removed on 2026-12-22. Resolve `.` to the test's own directory before the next run.
- [ ] Decide on a default for `fd_limit_per_thread` on AROS.
- [ ] Evidence write-up (W1-evidence.md).
- [ ] m68k: a qualified pair exists since 2026-12-22 (`~/aros-sdk/amiga-m68k/current`); not built with it yet.

## Owner notes

- W2 TLS server: also evaluate the AROS contrib mbedTLS as reference or alternative; the adaptation may stay within this project (roadmap note).

- W1 descriptor limit: prefer an adaptive default for `fd_limit_per_thread` based on available memory at context creation, accounting for per-descriptor allocation costs, effective AROS TCP/IP/socket limits and sensible lower and upper bounds. Preserve explicit application configuration and upstream API semantics. Review existing lws sizing mechanisms before adding port-specific logic; avoid duplication. Qualify the default across representative memory budgets (including low-memory targets when a qualified pair is available). Exact sizing formula and bounds remain to be evaluated; this is an owner design note, not a completed implementation.
