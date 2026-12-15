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

Gates may overlap; no gate complete. No prolonged candidate-selection phase. Do not claim untested capabilities or freeze API/ABI implicitly. After the port, assess whether it pays off through actual coverage, maintenance savings and resource costs. Shared mbedTLS improvement follows as a separate initiative; consumer adoption is progressive and separately authorized.

## WebSockets Express — W0–W3

W3 is the explicit completion boundary of the first functional delivery. Express comprises W0, W1, W2 and W3, with both static and native Exec shared libraries, SDK and examples, qualified HTTP client/server, HTTPS, SSE, WS/WSS client/server and MQTT client, and independent concurrent consumers and lifecycle. Essential TLS validation, resource cleanup, error handling and interoperability evidence are required before Express acceptance; comprehensive W5 qualification remains later. Preserve upstream API and capabilities; do not artificially disable features merely because they are outside Express. Opportunistically qualify naturally available features without delaying W3. W4–W6 remain the full roadmap continuation, not Express prerequisites. No automatic consumer migration or upstream acceptance is implied. Stop at W3 for owner review before proceeding to W4; no gate is claimed complete by this planning decision.

## Known AROS defects to fix later

Every possible AROS defect found while porting, kept here so that none is lost. Status is **verified** (reproduced, with the evidence named) or **suspected** (seen indirectly or inferred, still to be confirmed). Scope: AROS `37ec9a91d0`, hosted-x86_64 pair `2026-12-12-37ec9a91d0-image`, unless stated. Each fix is a change to the AROS repository and needs owner authorization. Until then the port carries the listed workaround and removes it once AROS is fixed. Rows marked Express block W2 acceptance.

### mbedTLS port (`workbench/libs/mbedtls`)

| Id | Status | Defect | Effect | Port workaround | Blocks |
|---|---|---|---|---|---|
| AROS-MBEDTLS-1 | verified (link error) | `mbedtls_net_aros.c` defines `struct Library *SocketBase` instead of declaring it, and `mbedtls_net_init()` lazily opens bsdsocket.library without registering errno | A program linking `libmbedtls.a` and `libnet.a` (the standard bsdsocket autoinit) fails with a multiple definition of `SocketBase`. Without libnet, socket errno never reaches `errno` | `port/aros/src/lws-aros-mbedtls-net.c` supplies `mbedtls_net_init()` so the AROS object stays out of the link | consumers of mbedTLS's own net layer |
| AROS-MBEDTLS-2 | verified (unresolved symbols) | The SDK installs upstream's default `mbedtls_config.h`, while the archives are built with `mbedtls_aros_config.h`, which is not installed | Consumers compile against another configuration than the archives they link: unresolved symbols at best, mismatched structure layouts at worst | copy in `port/aros/include/mbedtls_aros_config.h` | all mbedTLS consumers |
| AROS-MBEDTLS-3 | verified (configuration) | `mbedtls_aros_config.h` is client-only: no `MBEDTLS_SSL_SRV_C`, `MBEDTLS_SSL_ALPN`, `MBEDTLS_FS_IO`, `MBEDTLS_THREADING_C`, `MBEDTLS_CIPHER_MODE_CFB` or session tickets | No TLS server (no WSS/HTTPS server), no HTTP/2 over TLS, TLS state not thread-safe | file loading through lws; ALPN and CFB disabled at compile time | Express: W2 HTTPS and WSS server |
| AROS-MBEDTLS-4 | verified (configure refuses) | Upstream mbedTLS lacks the QUIC transport API HTTP/3 needs; warmcat's patched mbedTLS has it | No HTTP/3/QUIC | `LWS_WITH_HTTP3=OFF` | W4 |

### C runtime, clock and headers

| Id | Status | Defect | Effect | Port workaround |
|---|---|---|---|---|
| AROS-CLOCK-1 | verified (`port/tests/clock-probe.c`, hosted) | `clock_gettime(CLOCK_MONOTONIC/REALTIME)` and `gettimeofday()` advance in steps of about 4.4–4.9 ms, while `clock_getres()` reports 1 µs (Linux control: ~100 ns steps) | Timers, deadlines and latency measurements below ~5 ms are invisible, and the reported resolution is wrong. m68k not measured | none; timing evidence is reported with this resolution |
| AROS-TIME-1 | verified ([time.log](../AI_context/research/w0-evidence/time.log), hosted) | The hosted system clock runs on the host's local time, and posixc returns it as UTC: `time()` was 10,797 s behind host UTC with the host at UTC−3, and `gmtime()` equals `localtime()` | TLS validity checks are off by the UTC offset. West of UTC, recently issued certificates are "not yet valid"; east of UTC, expired ones are still accepted for hours. Cookies, logs and protocol timestamps are off too. Whether native AROS behaves the same (locale timezone, RTC) is not verified | none in the library; test certificates start a day back |
| AROS-CRT-1 | verified (compiler diagnostics) | `time_t` is a 32-bit `int` on x86_64 | Year 2038 overflow for certificate validity, cookies and timers | none |
| AROS-CRT-2 | verified (header) | posixc `FD_SETSIZE` is 64 | `select`/`WaitSelect` cover at most 64 descriptors, which caps lws connections per service task | `poll()` shim fails with `EINVAL` above the limit |
| AROS-CRT-3 | verified (`-Wmissing-field-initializers` in lws `logs.c`) | The pthread static mutex initializer leaves `struct SemaphoreRequest` `sr_Pad` uninitialized | Every consumer of `PTHREAD_MUTEX_INITIALIZER` built with `-Wextra -Werror` fails | warning demoted |
| AROS-CRT-4 | suspected (header reading) | `defines/bsdsocket.h` hides `CloseSocket`/`WaitSelect` and others when `<pthread.h>` was included first, and `<pthread.h>` only provides the cancellation wrappers when the bsdsocket headers came first | With pthread.h first, socket calls may be undeclared | forced header includes bsdsocket first |

### Networking (bsdsocket, AROSTCP, net headers)

| Id | Status | Defect | Effect | Port workaround |
|---|---|---|---|---|
| AROS-NET-1 | verified (link probes) | No `poll()`, `socketpair()`, `getifaddrs()`/`<ifaddrs.h>`, `eventfd`; `getaddrinfo`, `inet_ntop` and `inet_pton` only with `__CONFIG_ROADSHOW__` | Portable network code needs shims or special defines | `poll()` over `WaitSelect()`, builtin getifaddrs, `__CONFIG_ROADSHOW__` |
| AROS-NET-2 | verified (`-Wpointer-sign`) | The `inet_ntop` binding returns `STRPTR` (`unsigned char *`), not POSIX `const char *` | Type errors in conforming callers | cast in the lws patch |
| AROS-NET-3 | verified (runtime log), cause unknown | The SIOCGIFCONF interface enumeration (lws builtin getifaddrs) fails with errno 12 (ENOMEM) in the hosted guest | Interface listing and binding by interface name fail | none yet; investigate the AROSTCP ioctl |
| AROS-NET-4 | suspected | `<net/if.h>` has only `IFF_DRV_RUNNING`, not the userland `IFF_RUNNING` | Portable code using `IFF_RUNNING` fails to build | generic define in the lws patch |
| AROS-NET-5 | suspected (documented by the AROS libssh port, not reproduced here) | `<net/if.h>` and `<netinet/tcp.h>` are not self-contained | Include order matters | forced header includes the prerequisites |
| AROS-NET-7 | verified (one [capture](../AI_context/research/w0-evidence/net/tcpdump-first-connect.log); capture began ~1 s after boot of the namespace, so PROBE_WAIT is not observed) | AROSTCP's IPv4 address conflict detection mostly follows RFC 5227: 3 probes 1.27 s and 1.60 s apart (PROBE_MIN–PROBE_MAX 1–2 s), and the announcement 2.13 s after the last probe (ANNOUNCE_WAIT 2 s). It deviates in two ways: only **one** ARP announcement is sent, where RFC 5227 §2.3 requires ANNOUNCE_NUM = 2 spaced 2 s apart; and outbound traffic is held ~2 s past the point where §2.1.1 allows the address to be used (first SYN 1.9 s after the announcement). Separately, and not an RFC matter, `startnet` returns before the address is usable | The first outbound connection after boot waits ~7 s: ~5 s mandated by RFC 5227, ~2 s beyond it. Programs started right after `startnet` look slow or time out | test warm-up connection |
| AROS-NET-6 | verified by design | Socket descriptors belong to the task that opened its bsdsocket base, and pipes are posixc descriptors that `WaitSelect()` cannot wait on | Unix-style cross-thread wakeups do not work | Exec signal wake (`lws_aros_wake.h`): the native design, not a workaround |

### Tools

| Id | Status | Defect | Effect | Port workaround |
|---|---|---|---|---|
| AROS-TOOL-1 | verified in the 2026-12-06 W0 research, not re-run | A plain `strip` removes the relocation sections that AROS ELF executables need | The stripped program faults at startup | use `strip --strip-debug` |
