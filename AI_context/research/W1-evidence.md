# W1 evidence: static library, SDK, upstream examples and tests

2026-12-23. libwebsockets v5.1.0 (`5f39aa483`), pairs `hosted-x86_64/2026-12-22-d02e9b6ff6-gcc10.5` and `amiga-m68k/2026-12-22-5728b2fb7e-gcc6.5`. Raw results: [w1-evidence](w1-evidence/). **Accepted by the owner on 2026-12-23 for hosted x86_64.** m68k stays open.

## Results, hosted x86_64

| Check | Result |
|---|---|
| Upstream examples and tests | 177 programs build; 7 targets need POSIX that AROS lacks (fork, socketpair, mkdirat, mkdtemp, termios) |
| Upstream api-tests in the guest (`run-ctest-aros.py`) | 196 registered: **136 pass, 6 fail, 54 not run**, no hang |
| Interoperability with an independent Python peer (`run-net.sh`) | WS both ways; WSS client and WSS server, server with TLS 1.3 and 1.2; wrong name and wrong CA refused |
| mbedTLS profile selection (`check-tls-link.sh`) | 8 of 8 |
| Served files (`run-serve.sh`) | 120 of 120; see Security |
| Descriptor default (`fd-default.c`) | 12 of 12 across 32, 64, 256 and 1024 MB; before, the default failed at every size |

The six failures:

| Test | Cause | Status |
|---|---|---|
| client-final-callback | Expects a route to an unreachable address. Fails the same way on Linux without routes | test condition |
| dir-notify, tls-cert-rotate | lws has no directory watch for AROS. Renewal works when the program calls `lws_tls_cert_updated()` | limitation; `StartNotify()` could provide it |
| ss-endpoint-subst | Unix domain sockets | not in AROS |
| stdin-cmdline | stdin cannot be made nonblocking (AROS-CRT-6) | limitation |
| ws-server-threads-smp | One context used from several tasks; sockets belong to the task that opened bsdsocket.library | limitation, by design of AROS |

**Not run, so not covered:** 45 tests are CMake scripts that drive several programs from the host, 4 need such a fixture and 5 are among the targets that do not build. The Linux control passes 214 of 214 with a wider configuration.

## Security

Two ways to read files that should not be served were found and closed. Both come from AmigaDOS path rules and affect any lws file server on AROS.

1. A URL holding a volume name (`/SYS:secret.txt`, `/:secret.txt`, also encoded) was served from outside the mount.
2. A mount protected by a password was served without it when the URL changed the case (`/PRIVATE/index.html`).

`:` is now refused, paths are cleaned of empty components, and lws' own check for case-folding filesystems is enabled. The evidence before the fix covers the first of the five server set-ups; the driver stopped there. Upstream's http-basic-auth test, which failed for the second reason, passes.

On a system without an entropy source, context creation fails. It does not fall back to weak random numbers (m68k, below).

## Memory

System memory, client and server ends of each connection together:

| | x86_64 | m68k |
|---|---|---|
| Context with two vhosts | about 70 KB | about 85 KB |
| WebSocket connection, both ends | 12 KB | 7 to 15 KB |
| WSS connection, both ends | 96 KB (about 48 KB an end) | not measured |

- **No leak in lws found:** contexts created and destroyed without connections give everything back over 5 cycles.
- **AROSTCP keeps about 5 KB for each closed connection for about 60 s** (TIME_WAIT). A program without lws shows the same growth, and the memory returns after a minute. It matters on small machines with many short connections.
- 184 to 250 KB stay with the stack after the first burst. Whether that is a one-time pool was not checked.
- The descriptor default plans 10 KB a connection from 1/8 of the free memory. With TLS at 48 KB an end, a full table could take about 60% of it: programs serving TLS on small machines should set their own limit.

## Descriptor default

lws indexed its tables by descriptor number up to 2560. On AROS numbers are system-wide, so a context could not even be created once other programs held enough of them; an explicit limit of 4000 failed too. The tables are now always sized to a count. With 0, the count comes from free memory: 164 with 12 MB free, 574 with 44 MB, 2560 (upstream's fallback) from about 200 MB. A value set by the program is used unchanged. A lookup in a full table of 2560 takes about 3 µs on x86_64 and 334 µs on the emulated 68030, where the default is smaller (846 with 65 MB free).

## m68k, big-endian

The library, SDK and 176 upstream programs build. The emulated Amiga (Amiberry, 68030) **has no entropy source, so lws refuses to run there as delivered.** To run the protocol code, test programs only were linked with `port/tests/test-entropy.c`, which reads a seed made by the host.

With that seed:

- WebSocket echo of 1000 and 65000 byte messages, and wake-ups between tasks: pass.
- WSS, client and server on the same machine, chain and name verified: pass.
- mbedTLS alone, TLS 1.3 and 1.2: pass. **A handshake takes 27 s** (client 18 s, server 9 s) with generic 68000 code; code for 68020 and above was not tried.
- lws' default time limits close such a connection. `timeout_secs`, `connect_timeout_secs` and `timeout_secs_ah_idle` (10 s, which also bounds a server's handshake) have to be raised.
- Upstream api-tests: 40 of the 94 that need no other program passed, among them HTTP/1, HTTP/2, HPACK, SSE, gzip, fragmentation and cookies. http-attack-h1s failed on the handshake time. http-basic-auth, http-client-multipart and http-attack-h2 failed for lack of their data files; repeated with them, http-attack-h2 passed 211 checks and http-basic-auth its checks up to the TLS part without a failure, but neither finished in the time given, and multipart did not run. The other 50 were not reached or did not finish.

No byte-order defect was found in what ran. This is not the endianness audit, which remains open.

## Changes to lws

One patch, `port/patches/0001-aros-unix-platform.patch`. Suited to upstream lws: the access mode of the cookie jar's lock file, and closing the jar before replacing it.
