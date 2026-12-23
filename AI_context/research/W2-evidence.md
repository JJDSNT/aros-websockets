# W2 evidence: HTTP, SSE, WebSocket and MQTT

2026-12-23. libwebsockets `v5.1-stable` at `9710f89f8a` with port patches 0001 to 0006, pairs `hosted-x86_64/2026-12-22-d02e9b6ff6-gcc10.5` and `amiga-m68k/2026-12-22-5728b2fb7e-gcc6.5`. Raw results: [w2-evidence](w2-evidence/). Everything is checked against an independent peer.

**Accepted by the owner on 2026-12-23 for hosted x86_64**, with the limits and open items below. m68k is not qualified.

## Criteria (owner, 2026-12-23)

- **Blocks:** a transfer corrupted or cut in the qualified scenarios, or a regression caused by the port's code.
- **Does not block:** a proven defect of AROSTCP or of upstream libwebsockets, or the residual failure below, all documented. See the [qualification principle](../../docs/qualification.md).

## Results: final library, one complete run

| Check | Result |
|---|---|
| HTTP and HTTPS server: HTTP/1.1, HTTP/2, files, ranges, POST, SSE | 46 of 46 |
| HTTP and HTTPS client, redirects, wrong name and wrong CA refused | 49 of 49 |
| MQTT client, plain and TLS, QoS 0, 1 and 2 | 8 of 8 |
| Autobahn, server | 516 of 517; 2.10 fails |
| Autobahn, client | 516 of 517; 2.10 fails |
| Large compressed messages with pings (`run-pmd.sh`) | 1733 messages, 185 MB |
| Peers that are silent, stall, drip, reset or do not read | HTTP 12 of 12, HTTPS 13 of 13, client pass |
| Slow readers: 40, 80, 110; HTTP and HTTPS; network and inside AROS | all whole, compared by content |
| Load, 6 times 320 connections, HTTP and HTTPS | 15 of 15 each |
| Send buffer policy: default, off, own values | pass |
| Upstream api-tests | 161 pass, 6 fail, 57 not run |
| W1 checks: WS, WSS, served files, descriptors, TLS profiles, memory | all pass |
| Protocol code on m68k with a test-only seed | 6 of 6 |

Raw: [summary](w2-evidence/final-regression.txt), [limits and load](w2-evidence/limits.txt), [Autobahn](w2-evidence/autobahn-final.txt), [HTTP server](w2-evidence/http-server-final.txt), [HTTP client](w2-evidence/http-client-final.txt), [MQTT](w2-evidence/mqtt-final.txt). The library is the one of commit `e3e31d0`.

The api-tests that fail are the six of W1, limits of AROS or of the test's conditions ([W1 evidence](W1-evidence.md)). The 57 that do not run need several programs driven from the host, or do not build.

**Autobahn 2.10 is the only conformance case that fails.** It wants a pong for each of ten pings. lws answers the most recent, which RFC 6455 allows (LWS-4). The suite also remarks on who closes the TCP connection in some server cases that pass (LWS-5, open).

## Open: residual failure of undetermined origin

Upstream's `ws-server-examples` sometimes ends with "a client that kept up was closed": the example disconnects a slow reader that got nothing for 5 s. No data is corrupted.

| 10 guests at once | Failures |
|---|---|
| Stack's own `send()`, without patch 0006 | 2 of 30 |
| Patch 0006 without the reduction of buffers | 1 of 10 |
| Patch 0006, final | 1 of 10 |

- **It exists without patch 0006**, so the patch did not create it.
- **Its origin is not determined.** AROSTCP, libwebsockets, the hosted guest's scheduling and the test's own time limit are all possible; nothing measured singles one out. It is not attributed to any of them. The other port patches were present in all variants, and the test was not run on Linux under equal load.
- The final version did not fail in 6 runs with 6 guests at once, nor in the complete run. It did once in 3 in a round where 12 guests ran by mistake.

It is followed up as AT-P04 in the [AROSTCP roadmap](https://github.com/JJDSNT/aros-mdns/blob/main/docs/arostcp/roadmap.md), as an investigation. Runs: [ws-server-examples.txt](w2-evidence/ws-server-examples.txt).

## Defects found, by origin

| Origin | Defect | Outcome |
|---|---|---|
| libwebsockets | LWS-1 to LWS-4 and LWS-6 | corrected, patches 0002 to 0005, each on its own; upstream candidates, not submitted |
| libwebsockets | LWS-5 | open, no practical effect found ([register](../../docs/upstream-defects.md)) |
| AROSTCP | `send()` may take part of the data and return `ENOBUFS`; the buffer pool has no backpressure | worked around, patch 0006; registered as AT-M07, AT-P02 and AT-P03 |
| This port | reducing buffers to 16 KB slowed the loopback and made `ws-server-examples` fail in 3 of 6 runs | corrected: at least four segments |
| Test environment | the wall clock of WSL is stepped by 2.2 s about every 35 s, which looked like pauses | the main tests use the monotonic clock |
| Undetermined | the residual failure above | documented |

## File transfers and fairness (LWS-6, patch 0005)

Upstream sends a file for as long as the socket takes it, and nobody else is served meanwhile. The patch ends a turn after 2 ms.

| | Throughput, several clients | Worst wait of a small request |
|---|---|---|
| Linux, upstream | about 400 MB/s | 413 to 558 ms; 6.6 s in another run |
| Linux, turns of 64 KB (rejected) | about 300 MB/s | 6 to 14 ms |
| Linux, 2 ms | about 386 MB/s (-4%) | about 30 ms |
| AROS, upstream | about 9.3 MB/s | 1.3 to 3.9 s |
| AROS, 2 ms | about 9.0 MB/s (-3%) | about 57 ms |

## Slow readers and send buffers (patch 0006)

AROSTCP's connections share one pool of 4 MB (1 MB on m68k). Without the patch, 24 of 40 downloads to slow readers were cut. With it, every transfer to 40, 80 and 110 slow readers arrives whole, compared by content, over HTTP and HTTPS, from the network and inside AROS ([slow-readers.txt](w2-evidence/slow-readers.txt)).

- The reduction is **enabled by default**: after 8 descriptors in a context, new connections get 16 KB (8 KB on m68k), and never less than four TCP segments. A program sets its own values or turns it off with `lws_aros_set_send_buffer()`. Reasons and costs: [README-AROS](../../port/sdk/README-AROS.md#send-buffers).
- **Possible cost on slow links, calculated and not measured:** a connection with 16 KB cannot exceed about 1.6 MB/s at 10 ms of round trip, 320 KB/s at 50 ms and 160 KB/s at 100 ms. Not a W2 objective.
- **The patch is frozen** (owner). It is a workaround, to be removed once AROSTCP is corrected and libwebsockets requalified.

## Memory

Criterion: no endless growth and no leak. The stack does not have to give its reserve back.

| After | HTTP | HTTPS |
|---|---|---|
| 3 loads, one minute later | 535 KB kept by the stack | 139 KB |
| 6 loads, one minute later | 733 KB | 139 KB |
| The program's own part, end against start | 107 KB less | 174 KB less |

AROSTCP keeps the buffers it once needed until it stops, 4 MB at most.

## Limits of this qualification

- **m68k:** the protocol code runs with a test-only seed. As delivered lws does not start there, for lack of an entropy source.
- **Endianness:** the audit is open. Nothing here qualifies big-endian.
- TLS: more than 32 client handshakes at the same moment in one program fail, as mbedTLS has 32 key slots. Seen with a test program that uses mbedTLS directly, not with lws.
- One guest, one machine and a local network: no real hardware, packet loss or high latency.
- One context is served from one task.
- No API or ABI is frozen. `lws_aros.h` is provisional; its form in the shared library is a [W3 decision](../../docs/roadmap.md#to-decide-in-w3-lws_arosh-in-the-abi-of-the-shared-library-owner-2026-12-23).

## Reproduce

`port/tests/`: `run-limits.sh NAME http|https|client|slow|slows|local|buffers|load|loads`, `run-http.sh`, `run-http-client.sh`, `run-mqtt.sh`, `run-pmd.sh`, `run-autobahn.sh`, `run-ctest-aros.py`, `run-m68k.sh`, `run-accept.sh`, `fair.py`, `loop-sndbuf.c`. Patches one by one: [port/patches](../../port/patches/README.md).
