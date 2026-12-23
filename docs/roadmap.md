# Port roadmap

Decision 2026-12-14: libwebsockets port is the priority; previous Wslay-first research and standalone websocket.library design are superseded. Both static and native shared deliverables are required.

| Gate | Scope |
|---|---|
| W0 | Check existing AROS/contrib/Ports for reusable work, pin upstream release, licenses, dependencies and build configuration; begin port directly |
| W1 | Portable source adaptation and static library, SDK and upstream examples |
| W2 | HTTP client/server, SSE, WS/WSS client/server and MQTT client qualification; existing TLS backend |
| W3 | Native Exec shared library, original API integration, SDK stubs, independent concurrent consumers and lifecycle |
| W4 | Broader upstream features, dependency and target qualification, including HTTP/2, HTTP/3/QUIC and other upstream capabilities where supported; explicit limitations |
| W5 | Security, interoperability, resource measurements and static/shared comparison; upstream contribution packaging |
| W6 | Final acceptance and benefit assessment against actual consumer needs |

**Acceptance follows the [qualification principle](qualification.md)** (owner, 2026-12-23): a defect shown to be upstream's at the same revision does not block a gate; it is documented in the [register](upstream-defects.md).

Gate status: **W0 accepted by the owner on 2026-12-15 for hosted x86_64** ([ISSUE-0001](../AI_context/issues/ISSUE-0001.md), [evidence](../AI_context/research/W0-evidence.md)). On m68k the library builds and its protocol code runs since 2026-12-23, with a test-only seed: the emulated Amiga has no entropy source ([W1 evidence](../AI_context/research/W1-evidence.md)). **W1 accepted by the owner on 2026-12-23 for hosted x86_64** ([ISSUE-0002](../AI_context/issues/ISSUE-0002.md), [evidence](../AI_context/research/W1-evidence.md)), with the reuse of the AROS mbedTLS port and the selectable build profiles. **W2 accepted by the owner on 2026-12-23 for hosted x86_64** ([ISSUE-0003](../AI_context/issues/ISSUE-0003.md), [evidence](../AI_context/research/W2-evidence.md)). W3 to W6 are not complete.

### Open after W1, not blocking W2 (owner decision, 2026-12-23)

- **m68k is not qualified.** Shown to be viable big-endian, TLS 1.2 and 1.3 included, with a test-only seed. 40 upstream tests passed, 4 were not settled and 50 did not run or finish. lws does not start there as delivered: no secure entropy source, a [cross-cutting AROS gap](https://github.com/JJDSNT/aros-sdk#cross-cutting-aros-gaps).
- **Upstream tests not run on x86_64:** 54 of 196 (45 host-driven scripts, 4 fixtures, 5 not built).
- **TLS on a 68030:** 27 s for a handshake in the emulator with generic 68000 code. lws' default time limits are too short for it.
- **AROSTCP:** AT-M06 (`ioctl()` on sockets) and AT-P01 (memory during TIME_WAIT, to investigate) in the [AROSTCP roadmap](https://github.com/JJDSNT/aros-mdns/blob/main/docs/arostcp/roadmap.md).
- The endianness audit below.

### Open after W2 (owner decision, 2026-12-23)

None of these is authorized to start.

- **m68k** stays unqualified, as after W1.
- **Endianness audit:** pending, below.
- **Upstream defects:** LWS-5 is open. The corrections of LWS-1 to 4 and 6 are candidates for upstream; submitting them needs authorization ([register](upstream-defects.md)).
- **AROSTCP workarounds to remove:** patch 0006, the pause in `poll()` and `lws_aros_set_send_buffer()`, once AT-M07, AT-P02 and AT-P03 are corrected in the stack and lws is qualified again. AT-M07 is the first front.
- **Residual failure of `ws-server-examples` under overload:** origin undetermined (AT-P04).
- **Throughput on links with high latency:** calculated, not measured.

### To decide in W3: `lws_aros.h` in the ABI of the shared library (owner, 2026-12-23)

W2 adds the port's first public contract beyond the upstream API, provisional like the rest of the SDK:

    void lws_aros_set_send_buffer(unsigned int connections, unsigned int bytes);

The reduction of send buffers is **enabled by default** (after 8 descriptors, 16 KB; 8 KB on m68k). `bytes` 0 turns it off. It applies to connections made after the call. Defaults and costs: [README-AROS](../port/sdk/README-AROS.md#send-buffers).

- **Scope.** The two values, and the flag that `poll()` reads when the stack is short of buffers, are globals of the program in the static library. In an Exec library shared by several programs, one would change the policy of all. They need state for each opener, or for each context. They join the globals of the [W0 audit](../AI_context/research/W0-evidence.md#shared-library-audit-input-to-w3).
- **Form.** Whether it stays a function with a vector of its own, takes a context, or becomes a creation option. The owner asks that configuration for each context be evaluated first; nothing is decided yet.
- **Name and header.** Port functions carry `lws_aros_`, apart from upstream's names, so that the upstream API stays unchanged.
- **Values.** The defaults follow AROSTCP's pool and may change with it. The ABI should promise the function, not the numbers.

W2 TLS server note: settled in W1 on 2026-12-23. The existing AROS port of mbedTLS, in the main tree, is reused with a client and server profile; see the [evaluation](../AI_context/research/W1-mbedtls-profile.md).

Gates may overlap. No prolonged candidate-selection phase. Do not claim untested capabilities or freeze API/ABI implicitly. After the port, assess whether it pays off through actual coverage, maintenance savings and resource costs. Shared mbedTLS improvement follows as a separate initiative; consumer adoption is progressive and separately authorized.

## WebSockets Express — W0–W3

W3 is the explicit completion boundary of the first functional delivery. Express comprises W0, W1, W2 and W3, with both static and native Exec shared libraries, SDK and examples, qualified HTTP client/server, HTTPS, SSE, WS/WSS client/server and MQTT client, and independent concurrent consumers and lifecycle. Essential TLS validation, resource cleanup, error handling and interoperability evidence are required before Express acceptance; comprehensive W5 qualification remains later. Preserve upstream API and capabilities; do not artificially disable features merely because they are outside Express. Opportunistically qualify naturally available features without delaying W3. W4–W6 remain the full roadmap continuation, not Express prerequisites. No automatic consumer migration or upstream acceptance is implied. Stop at W3 for owner review before proceeding to W4; no gate is claimed complete by this planning decision.

## Known AROS defects to fix later

Every possible AROS defect found while porting, kept here so that none is lost. Status is **verified** (reproduced, with the evidence named) or **suspected** (seen indirectly or inferred, still to be confirmed). Scope: AROS `37ec9a91d0`, hosted-x86_64 pair `2026-12-12-37ec9a91d0-image`, unless stated. Each fix is a change to the AROS repository and needs owner authorization. Until then the port carries the listed workaround and removes it once AROS is fixed. Rows marked Express block W2 acceptance.

### mbedTLS port (`workbench/libs/mbedtls`)

| Id | Status | Defect | Effect | Port workaround | Blocks |
|---|---|---|---|---|---|
| AROS-MBEDTLS-1 | verified (link error) | `mbedtls_net_aros.c` defines `struct Library *SocketBase` instead of declaring it, and `mbedtls_net_init()` lazily opens bsdsocket.library without registering errno | A program linking `libmbedtls.a` and `libnet.a` (the standard bsdsocket autoinit) fails with a multiple definition of `SocketBase`. Without libnet, socket errno never reaches `errno` | `port/aros/src/lws-aros-mbedtls-net.c` supplies `mbedtls_net_init()` so the AROS object stays out of the link | consumers of mbedTLS's own net layer |
| AROS-MBEDTLS-2 | verified (unresolved symbols) | The SDK installs upstream's default `mbedtls_config.h`, while the archives are built with `mbedtls_aros_config.h`, which is not installed | Consumers compile against another configuration than the archives they link: unresolved symbols at best, mismatched structure layouts at worst | resolved for lws: archives, headers and configuration ship as one checked profile ([evaluation](../AI_context/research/W1-mbedtls-profile.md)) | all other mbedTLS consumers |
| AROS-MBEDTLS-3 | verified (configuration) | `mbedtls_aros_config.h` is client-only: no `MBEDTLS_SSL_SRV_C`, `MBEDTLS_SSL_ALPN`, `MBEDTLS_FS_IO`, `MBEDTLS_THREADING_C`, `MBEDTLS_CIPHER_MODE_CFB` or session tickets | No TLS server (no WSS/HTTPS server), no HTTP/2 over TLS, TLS state not thread-safe | resolved for lws: the same AROS port built with a client and server profile (`port/build-mbedtls.sh`); AROS unchanged | no longer blocks W2 |
| AROS-MBEDTLS-4 | verified (configure refuses) | Upstream mbedTLS lacks the QUIC transport API HTTP/3 needs; warmcat's patched mbedTLS has it | No HTTP/3/QUIC | `LWS_WITH_HTTP3=OFF` | W4 |

### C runtime, clock and headers

| Id | Status | Defect | Effect | Port workaround |
|---|---|---|---|---|
| AROS-CLOCK-1 | verified (`port/tests/clock-probe.c`, hosted) | `clock_gettime(CLOCK_MONOTONIC/REALTIME)` and `gettimeofday()` advance in steps of about 4.4–4.9 ms, while `clock_getres()` reports 1 µs (Linux control: ~100 ns steps) | Timers, deadlines and latency measurements below ~5 ms are invisible, and the reported resolution is wrong. m68k not measured | none; timing evidence is reported with this resolution |
| AROS-TIME-1 | verified ([time.log](../AI_context/research/w0-evidence/time.log), hosted) | The hosted system clock runs on the host's local time, and posixc returns it as UTC: `time()` was 10,797 s behind host UTC with the host at UTC−3, and `gmtime()` equals `localtime()` | TLS validity checks are off by the UTC offset. West of UTC, recently issued certificates are "not yet valid"; east of UTC, expired ones are still accepted for hours. Cookies, logs and protocol timestamps are off too. Whether native AROS behaves the same (locale timezone, RTC) is not verified | none in the library; test certificates start a day back |
| AROS-CRT-1 | verified (compiler diagnostics) | `time_t` is a 32-bit `int` on x86_64 | Year 2038 overflow for certificate validity, cookies and timers | none |
| AROS-CRT-2 | verified ([fd evidence](../AI_context/research/w0-evidence/fd/), runs fd-1…fd-4; AROSTCP `amiga_syscalls.c`) | posixc `FD_SETSIZE` is 64, but descriptor numbers come from fd.library and are **system-wide**: every task's files and sockets share one numbering. A file opened, then a socket, gave 8 and 9. AROSTCP's own comment says the numbers "pass the per-base FD_SETSIZE once other tasks hold enough descriptors". The stack itself has no such limit: its table grows (4000 sockets in one task), and `WaitSelect()` takes larger bitmaps (descriptor 78 polled correctly) | Any program that uses a standard `fd_set` breaks as soon as other tasks hold ~60 descriptors, even if it has only one socket itself. Verified: lws-loopback with the 64-bit `fd_set` shim failed outright while another task held 70 sockets | `poll()` shim sizes its bitmaps to the highest descriptor; no limit below the stack's |
| AROS-CRT-3 | verified (`-Wmissing-field-initializers` in lws `logs.c`) | The pthread static mutex initializer leaves `struct SemaphoreRequest` `sr_Pad` uninitialized | Every consumer of `PTHREAD_MUTEX_INITIALIZER` built with `-Wextra -Werror` fails | warning demoted |
| AROS-CRT-4 | suspected (header reading) | `defines/bsdsocket.h` hides `CloseSocket`/`WaitSelect` and others when `<pthread.h>` was included first, and `<pthread.h>` only provides the cancellation wrappers when the bsdsocket headers came first | With pthread.h first, socket calls may be undeclared | forced header includes bsdsocket first |
| AROS-CRT-5 | verified (`port/tests/file-probe.c`) | `open(name, O_CREAT\|O_EXCL)` without an access mode fails with `EINVAL`: `O_RDONLY` is not 0 on AROS, so "no mode" is not read-only as on Unix. POSIX requires a mode, so this is a portability trap, not a violation | Lock files made this way fail; the lws cookie jar could not be written | patch in lws adds `O_WRONLY`; suitable for upstream lws |
| AROS-CRT-6 | verified (`port/tests/file-probe.c`) | `fcntl(F_SETFL, O_NONBLOCK)` on console or redirected stdin fails, with errno left at 0 | stdin cannot join an event loop | none |
| AROS-CRT-7 | verified (link error) | No `timegm()` | Code falls back to `mktime()`, which on AROS takes the time as UTC | none needed |

### Networking (bsdsocket, AROSTCP, net headers)

| Id | Status | Defect | Effect | Port workaround |
|---|---|---|---|---|
| AROS-NET-1 | verified (link probes) | No `poll()`, `socketpair()`, `getifaddrs()`/`<ifaddrs.h>`, `eventfd`; `getaddrinfo`, `inet_ntop` and `inet_pton` only with `__CONFIG_ROADSHOW__` | Portable network code needs shims or special defines | `poll()` over `WaitSelect()`, builtin getifaddrs, `__CONFIG_ROADSHOW__` |
| AROS-NET-2 | verified (`-Wpointer-sign`) | The `inet_ntop` binding returns `STRPTR` (`unsigned char *`), not POSIX `const char *` | Type errors in conforming callers | cast in the lws patch |
| AROS-NET-3 | verified (direct probe and source, W1); tracked as AT-M06 | posixc passes `ioctl()` on a socket to the AROSTCP descriptor hook, which handles only `FIONBIO` and `FIONREAD` (`amiga_fdhooks.c`) and answers `EINVAL` to `SIOCGIFCONF` and the other interface requests. `IoctlSocket()` answers them correctly | lws read `EINVAL` as "buffer too small" and grew the buffer until errno 12. Any portable program listing interfaces through `ioctl()` fails | `ioctl` is mapped to `IoctlSocket` in the forced header; interface listing works. The public `getifaddrs()` is planned as AT-M02 in the [AROSTCP roadmap](https://github.com/JJDSNT/aros-mdns/blob/main/docs/arostcp/roadmap.md) (aros-mdns) |
| AROS-NET-10 | verified (`slow-many.py`, W2; AROSTCP source) | The buffers of all connections share one pool of 4 MB (1 MB on m68k), and a connection may hold 128 KB (16 KB on m68k). Some 32 slow readers use it up. `send()` then fails with `ENOBUFS`, which can also hide that part of the write was taken, and connections stall | Transfers cut or stalled, for every program on the stack | tracked as AT-M07, AT-P02 and AT-P03 in the AROSTCP roadmap; patch 0006: smaller buffers with many connections, configurable, and `ENOBUFS` taken for "not now" |
| AROS-NET-11 | observed (W2); by design | The pool is not given back when connections or programs end, only when the stack stops. Bounded by the pool's maximum | Up to 4 MB look lost after a load | none needed |
| AROS-NET-4 | suspected | `<net/if.h>` has only `IFF_DRV_RUNNING`, not the userland `IFF_RUNNING` | Portable code using `IFF_RUNNING` fails to build | generic define in the lws patch |
| AROS-NET-5 | suspected (documented by the AROS libssh port, not reproduced here) | `<net/if.h>` and `<netinet/tcp.h>` are not self-contained | Include order matters | forced header includes the prerequisites |
| AROS-NET-7 | **refuted** ([ACD evidence](../AI_context/research/w0-evidence/net/acd/README.md), capture 2) | Suspected: AROSTCP sends only one ARP announcement, where RFC 5227 §2.3 requires ANNOUNCE_NUM = 2, ANNOUNCE_INTERVAL 2 s apart. Capture 1 seemed to show this, but it ended before the second announcement was due. Capture 2 shows both announcements, 2.09 s apart, and the probes and waits within RFC 5227 bounds. `sana2arp.c` sends `ARP_DAD_ANNOUNCE_NUM` (2) | none: kept so the record is not lost | none |
| AROS-NET-8 | verified ([ACD evidence](../AI_context/research/w0-evidence/net/acd/README.md); source) | A SYN sent while the source address is tentative is dropped in `ip_output()`, and nothing resends it when the address becomes ready: it waits for TCP's next exponential retransmission (initial RTO 1 s, then 2 and 4 s). This is not an RFC 5227 violation, which says nothing about queued traffic; it is the stack's design ("a TCP SYN is sent again once it is ready") | A connection opened during conflict detection is established at connect + 1, 3, 7, 15… s, the first of these after the address is ready. Measured: 1.4 s and 1.9 s after the first announcement, 7.0 s after `connect()` in every boot. Worst case ~4 s past readiness inside the 3–7 s ACD window. The SYN's backoff also counts the dropped attempts | test warm-up connection |
| AROS-NET-9 | verified ([ACD evidence](../AI_context/research/w0-evidence/net/acd/README.md); `S/startnet`) | `startnet` returns once the `AROSTCP` port exists (`WaitForPort AROSTCP`), not when the configured addresses are ready. The stack offers what a wait would need (`SIOCGIFAFLAG_IN`, the `SBTC_SIG_ADDRESS_CHANGE_MASK` signal, `RTM_NEWADDR`), but no command or option of `startnet` uses it | Programs started right after `startnet` find the address tentative for 3–7 s: connections are slow (AROS-NET-8), and sends from a bound tentative address are dropped | test warm-up connection |
| AROS-NET-6 | verified by design | Socket descriptors belong to the task that opened its bsdsocket base, and pipes are posixc descriptors that `WaitSelect()` cannot wait on | Unix-style cross-thread wakeups do not work | Exec signal wake (`lws_aros_wake.h`): the native design, not a workaround |

### Tools

| Id | Status | Defect | Effect | Port workaround |
|---|---|---|---|---|
| AROS-TOOL-3 | verified (link map, W1) | The gcc specs put the SDK's library directory before the caller's `-L` | An archive named like one of the SDK's can never replace it, silently | profile-specific archive names |
| AROS-TOOL-2 | verified (lws build with test apps) | `x86_64-aros-gcc` rejects `-pthread` ("unrecognized command-line option") | Builds that add `-pthread` for pthread users (lws with test apps, many autotools/CMake projects) fail | lws CMake patch skips it on AROS; link `-lpthread` |
| AROS-TOOL-1 | verified in the 2026-12-06 W0 research, not re-run | A plain `strip` removes the relocation sections that AROS ELF executables need | The stripped program faults at startup | use `strip --strip-debug` |

## Endianness independence — priority audit (pending)

Owner-directed cross-cutting work item (2026-12-16), governed by [aros-sdk POLICY.md, section 7](https://github.com/JJDSNT/aros-sdk/blob/main/POLICY.md#7-endianness-independence). It is an explicit retrospective audit and a design constraint for new/changed work; it does not alter accepted milestones, their qualification scope, or the approved Express cutoff.

- [ ] Inventory and review libwebsockets configuration and upstream endian detection; HTTP/WS framing, WebSocket extended lengths/masking, TLS, MQTT, optional protocols and dependency boundaries; AROS socket and native shared-library adaptations. Separate own code, port/adaptation code and pinned third-party dependencies; identify byte-order contracts and implicit host-order assumptions.
- [ ] Record findings with exact affected source revisions and minimal regression cases; schedule and correct confirmed defects within the appropriate workstream rather than introduce speculative conversions or duplicate formats.
- [ ] Verify canonical byte vectors, relevant interoperability and regressions on little-endian and big-endian runtimes with the applicable SDK; report any unavailable target as pending with its blocker, not as qualified. Preserve existing accepted evidence and document new evidence in the project tracker.

Audit status: pending. Existing validation remains valid only for its documented scope. No new implementation authorization or change of delivery priority is implied.
