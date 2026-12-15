# W0 evidence — libwebsockets port preparation (2026-12-15)

Gate: [ISSUE-0001](../issues/ISSUE-0001.md). Branch `w0-lws-port`. Hosted x86_64 only. Cross-build and runtime evidence are kept apart below.

## Existing AROS work

| Where | Searched | Result |
|---|---|---|
| AROS main, `ac8f8469ba` (local tree) and the hosted pair's SDK | file names, linklibs, headers | No libwebsockets or other WebSocket library. Usable dependencies are mbedTLS 3.6.7 linklibs (`workbench/libs/mbedtls`), libpthread, posixc, `libnet` (bsdsocket autoinit), and libssh 0.12.2, a port whose `config.h` and SocketBase handling follow the same pattern used here |
| `aros-development-team/contrib`, `aros-development-team/ports` (GitHub trees, 2026-12-15) | paths matching websocket, lws, curl, ssl, mbed | No libwebsockets. contrib has curl 8.21.0 and OpenSSL 4.0.1 ports. They are outside the SDK and are not used here |

The earlier inventory (Aminet, OS4Depot, MorphOS, 2026-12-06) also found no native WebSocket library with an AROS ABI. Its Wslay track is superseded.

## Pinned sources

| Component | Pin | License |
|---|---|---|
| libwebsockets | [v5.1.0](https://github.com/warmcat/libwebsockets/tree/5f39aa483715b813f4d85a692fcb361b5d8d0c1b) `5f39aa483715b813f4d85a692fcb361b5d8d0c1b`, the latest release (2026-10-30). `v5.1-stable` was at `ded49e2f` | MIT. `lib/tls/mbedtls/wrapper` and `mbedtls-extensions.c` are Apache 2.0, built only with mbedTLS. Other retained BSD, zlib and OFL notices are listed in upstream `LICENSE` |
| mbedTLS | 3.6.7, the SDK archives of the pair | Apache 2.0 or GPL 2.0+ (upstream dual license) |
| Toolchain and SDK | pair `hosted-x86_64/2026-12-12-37ec9a91d0-image` (AROS `37ec9a91d0`, GCC 10.5.0) | — |

## Build (cross)

Reproduce with `port/build-aros.sh`. It clones the pin, verifies the hash, applies `port/patches/*.patch`, configures with `port/cmake/aros-x86_64.cmake`, builds, adds the compat objects to the archive and links the examples. It also builds the same test natively on Linux as a control.

Configuration: static library only, `LWS_WITH_MBEDTLS=ON`, `LWS_WITH_HTTP3=OFF`/`LWS_ROLE_QUIC=OFF` (see limitations), `LWS_WITH_STUB=OFF` (it implies spawn), `UNIX=ON` (the upstream unix platform and its warning set) and `LWS_HAVE_STRERROR=1`, because the forced header makes the probe give a false negative. Probes link executables (`CMAKE_TRY_COMPILE_TARGET_TYPE EXECUTABLE`), because compile-only probes reported absent functions as present. The banner reports `NET CLI SRV H1 H2 WS SS-JSON-POL ConMon ASYNC_DNS IPV6-on`.

| Result | Value |
|---|---|
| `libwebsockets.a` (static, includes the compat objects) | 2,315,776 bytes, sha256 `bb447fb5…c1c1` |
| Warnings (`-Werror` kept, only the conversion classes demoted) | 27: 14 `-Wsign-conversion`, 11 `-Wconversion`, 1 `-Wmissing-field-initializers` (AROS pthread static initializer), 1 deprecated |
| Linked without unresolved symbols | upstream `minimal-ws-server-echo`, `minimal-ws-client-echo`, `minimal-http-client`, and `port/tests/lws-loopback.c` |
| `lws-loopback` size | text 1,305,304, data 206,856, bss 33,420 bytes. This includes mbedTLS and is a stripped-down static program, not a measurement of the library cost |

### Port changes

Out of tree, in `port/aros/`:

- `include/lws_aros_config.h` (forced first include): bsdsocket inline bindings with `__CONFIG_ROADSHOW__`, a `SocketBase` lookup through `__lws_aros_SocketBase()` (as in libssh), and the mbedTLS configuration selection.
- `include/poll.h`, `src/lws-aros-poll.c`: `poll()` over `WaitSelect()`, sockets only, up to `FD_SETSIZE` (64).
- `src/lws-aros-net.c`: the weak default `SocketBase` lookup, and `if_nametoindex()` through miami.library (as in libssh).
- `src/lws-aros-mbedtls-net.c`: `mbedtls_net_init()`, the workaround for defect AROS-MBEDTLS-1.
- `include/mbedtls_aros_config.h`: verbatim copy at `37ec9a91d0` (defect AROS-MBEDTLS-2).

Upstream patch `port/patches/0001-aros-unix-platform.patch`: 13 files, +161/−7, sha256 `8aec8a80…1cb3`. The first runtime table used the 11-file version (`a0d8879d…9f81`); the service-wake change added the pipe operations.

- AROS-specific, guarded by `__AROS__`: no `sys/mman.h`; `syslog.h`; `CloseSocket()` for sockets; no `SO_PRIORITY`; no supplementary groups; `ETHER_ADDR_LEN`; netinet includes in the public header; `getentropy()` in place of `/dev/urandom`, with context creation failing closed when entropy.resource cannot deliver; the service wake through an Exec signal in place of the pipe.
- Generic, candidates for upstream: `IFF_RUNNING` from `IFF_DRV_RUNNING`; the builtin getifaddrs header in sysinfo; mbedTLS optional features guarded by mbedTLS's own macros (`MBEDTLS_SSL_ALPN`, `MBEDTLS_CIPHER_MODE_CFB`); certificate and key file loading through lws' `alloc_file()` when `MBEDTLS_FS_IO` is absent.

Link order: `-lwebsockets -lnet -lmbedtls -lmbedx509 -lmbedcrypto -lpthread`. `libnet` autoinit opens bsdsocket.library and registers the program's errno, which non-blocking connect/EAGAIN handling depends on.

## Runtime (hosted x86_64)

`port/run-aros.sh` composes the guest as an overlay: the pair's `guest/` and an inputs layer are read-only lower layers, and the run writes to its own upper layer in a private user and mount namespace, never to a copy of the image (POLICY section 6). It boots `AROSBootstrap` under `xvfb-run`, starts AROSTCP and runs the commands.

`lws-loopback` runs one context and one service loop. A ws server vhost on 127.0.0.1 echoes, and a client on the same context sends patterned binary messages, one in flight, verifying each echo byte by byte after reassembly. Logs and the lower-layer manifest are in [w0-evidence/](w0-evidence/).

| Workload | AROS hosted | Linux control (same source, lws without TLS) |
|---|---|---|
| 100 × 1 KiB | ok, 30 ms | ok, 4 ms |
| 1000 × 1 KiB | ok, 285 ms | ok, 35 ms |
| 50 × 64 KiB (64-bit extended length, fragmented delivery) | ok, 149 ms | ok, 39 ms |
| 2000 × 16 B | ok, 554 ms | ok, 60 ms |

The guest shut down cleanly (`bootstrap_rc=0`). The times are a single sample each, measured inside one process over loopback. They are not a performance claim. The AROS hosted clock advances in ~4.4–4.9 ms steps ([clock.log](w0-evidence/clock.log), defect AROS-CLOCK-1), so AROS times carry that resolution.

### Cross-thread service wake

`port/tests/lws-cancel.c`: an idle context is serviced on the main thread, a second pthread calls `lws_cancel_service()` 20 times, and each wake (`LWS_CALLBACK_EVENT_WAIT_CANCELLED`) is counted. The test also counts the loop iterations in one idle second, so a loop that cannot really wait is detected.

| Build | Result |
|---|---|
| Linux control | 20/20 wakes, 4 idle iterations/s, mean 101 µs |
| AROS, unix pipe (before) | **0/20 wakes**, 5 idle iterations/s: the pipe is a posixc descriptor, invisible to `WaitSelect()`, and its number could alias a bsdsocket descriptor |
| AROS, Exec signal wake (after) | 20/20 wakes, 6 idle iterations/s ([cancel.log](w0-evidence/cancel.log)). Latency is below the clock resolution |

Design (`port/aros/include/lws_aros_wake.h`): the service task allocates an Exec signal. `lws_cancel_service()` from any task becomes `Signal()`, and the `poll()` shim passes the signal in `WaitSelect()`'s mask and marks a stand-in UDP descriptor readable. Constraints: the context must be created on the task that services it, and there are at most 16 service tasks per program.

Runtime problems found and fixed along the way:

1. `/dev/urandom` missing: context creation failed. Now `getentropy()`.
2. A bus fault in `lws_server_get_canonical_hostname`. `SocketBase` was never opened, because the program had pulled the unopened definition from `libmbedtls.a`. Now `libnet` autoinit, plus the `mbedtls_net_init()` workaround.

## Interoperability and TLS (independent peer)

Peer: Python [websockets 17.4](https://pypi.org/project/websockets/17.4/), the pure wheel (sha256 `c6bd2c97…f9e9`) unpacked into `.work/peer-lib` with nothing installed. `port/tests/peer.py` runs it as an echo server (optionally TLS) or as a client that checks every echo. The AROS side is `port/tests/lws-peer.c`. Both use the same byte pattern.

Network: `port/run-aros.sh` with `RUN_NET=1` creates a tap `aros0` in a private user and network namespace (host 192.168.166.1, AROS 192.168.166.2 on `tap.device`). This takes no sudo, makes no change to the host network and does not use the registry's shared `aros0`. The idea comes from aros-mcp `tests/aros/run_hosted.py`, without its image copy.

TLS: `port/tests/make-certs.sh` creates a throwaway EC P-256 CA and a server certificate for `peer.test`, plus an unrelated CA. The AROS client loads the CA from a file (`SYS:certs/ca.pem`) through the lws file loader that replaces `MBEDTLS_FS_IO`. Reproduce everything with `port/tests/run-net.sh NAME`. Logs are in [w0-evidence/net/](w0-evidence/net/).

| Check (AROS ↔ Python peer) | Result |
|---|---|
| Linux control, lws-peer ↔ peer.py, both directions | ok, 200 × 4 KiB each way |
| AROS ws client, `peer.test` resolved by AROSTCP (`getaddrinfo`, db/hosts) | ok, 200 × 4 KiB, 119 ms |
| AROS **wss client**, mbedTLS 3.6.7, chain and name verified | ok, 200 × 4 KiB, 183 ms |
| wss, certificate name does not match (`wrong.test`) | refused: "CN does not match with the expected CN" |
| wss, server chain not signed by the trusted CA | refused: "not correctly signed by the trusted CA" |
| AROS ws server, Python client | ok, 200 × 4 KiB, 469 ms |

Configuration change: `LWS_WITH_SYS_ASYNC_DNS=OFF`. lws' own resolver looks for Unix resolver files and found no servers. With it off, lws resolves through the stack's `getaddrinfo` (`RS_getaddrinfo`), which follows AROSTCP's DHCP, `db/hosts` and `netdb` configuration, so the stack's own resolver is used instead of a second one. The cost is that resolution blocks the service loop.

Found along the way:

- The first outbound connection after `startnet` took ~7 s. The [capture](w0-evidence/net/tcpdump-first-connect.log) shows AROSTCP probing its own address (`who-has 192.168.166.2 tell 0.0.0.0`, RFC 5227 style) for ~5 s before using it; then SYN, handshake and data are immediate. A second connection in the same boot took 0 ms at the clock's resolution. The cause is the stack, not lws (AROS-NET-7). The checks start with a warm-up connection.
- The first TLS attempt failed with "certificate validity starts in the future". [time.log](w0-evidence/time.log): AROS `time()` was 10,797 s behind host UTC, with the host at UTC−3; `gmtime` equals `localtime` (AROS-TIME-1). The test certificates now start a day back. Real certificates issued within the last few hours fail the same way on any AROS west of UTC.

## Not yet verified (open W0/W1 items)

- TLS server: impossible with the SDK mbedTLS configuration (AROS-MBEDTLS-3). TLS client resumption, client certificates and large transfers are not exercised.
- Autobahn conformance suite: not run. The checks above are echo interoperability, not RFC 6455 conformance.
- Not covered by the tests: socket I/O from several tasks, abnormal task exit, and more than 64 descriptors (AROS-CRT-2). Cross-thread cancel is covered above.
- `getifaddrs` (builtin, SIOCGIFCONF) fails with errno 12 (AROS-NET-3) and needs investigation. Resolution through `getaddrinfo` blocks the service loop; non-blocking resolution would need an AROS async-DNS source.
- m68k and the native Exec shared library (W3) are not started. Per-task bases and errno need a design there, as `libnet` autoinit is per program.
- Not built: spawn/CGI (no fork), HTTP/3/QUIC.

## Limitations recorded

- HTTP/3/QUIC needs warmcat's patched mbedTLS (QUIC transport API). The CMake configuration refuses upstream mbedTLS (AROS-MBEDTLS-4).
- Every AROS defect found, verified or suspected (mbedTLS, clock, time_t, FD_SETSIZE, headers, networking, strip), is listed in the [roadmap](../../docs/roadmap.md#known-aros-defects-to-fix-later).
