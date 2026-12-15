# W0 evidence index

The summary and conclusions are in [W0-evidence.md](../W0-evidence.md). W0 was accepted on 2026-12-15 for hosted x86_64 ([ISSUE-0001](../../issues/ISSUE-0001.md)).

Every run booted an overlay guest of the hosted-x86_64 pair `2026-12-12-37ec9a91d0-image` through `port/run-aros.sh`. Each `manifest*.txt` names the pair, the image and the sha256 of every input. Home paths appear as `~`.

| Path | What | Reproduce |
|---|---|---|
| `l-*.log`, `manifest.txt` | First WS loopback runs (4 workloads) | `lws-loopback` via `port/run-aros.sh` |
| `cancel.log`, `manifest-cancel.txt` | Cross-thread `lws_cancel_service()` through the Exec signal wake | `lws-cancel` |
| `clock.log` | Clock resolution (AROS-CLOCK-1) | `port/tests/clock-probe.c` |
| `time.log` | `time()` against host UTC (AROS-TIME-1) | `port/tests/time-probe.c` |
| `net/` | Interoperability and TLS against the Python websockets 17.4 peer | `port/tests/run-net.sh NAME` |
| `net/acd/` | AROSTCP address conflict detection: two captures, client logs, source reading (AROS-NET-7 refuted, NET-8, NET-9). Kept for an independent AROSTCP fix | see `net/acd/README.md` |
| `fd/fd-1` | Descriptor probes, and the old 64-bit `fd_set` shim failing while another task held 70 sockets | `fd-probe` + `lws-loopback` |
| `fd/fd-2`, `fd/fd-3` | New shim: 50/200/500/1000 simultaneous connections; lws ceiling of 2560 descriptor numbers | `lws-peer server` + `peer.py client --parallel N` |
| `fd/fd-4` | `fd_limit_per_thread` lifting the 2560 ceiling | `LWS_PEER_FDLIMIT=256` |
| `regression-w0end/` | Final regression on the closing code: loopback ×4, cancel, network/TLS suite | as above |
| `features-build.txt` | Feature variant cross-build (MQTT and 11 other options) and its `lws_config.h` | `LWS_BUILD_DIR=… LWS_EXTRA_CMAKE=… port/build-aros.sh` |

Not covered by this evidence: m68k (pending), TLS server (AROS-MBEDTLS-3), Autobahn, HTTP/SSE/MQTT runtime, several tasks doing socket I/O.
