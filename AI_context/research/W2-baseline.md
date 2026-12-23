# Change of base: v5.1.0 to v5.1-stable

2026-12-23, authorized by the owner. The port now builds upstream's `v5.1-stable` branch, pinned to `9710f89f8afcc63cc133c8cd497481a9d6412939` (2026-12-22), instead of the release v5.1.0 (`5f39aa483`, 2026-10-30). The pin is a commit, not the branch: a build is reproducible, and the next move is a decision again.

## Why

W2 found three defects of v5.1.0. All were reproduced with the same lws on Linux, and all are fixed in the branch:

| Defect in v5.1.0 | Effect | Upstream fix |
|---|---|---|
| Inflated chunks lost while receiving large compressed messages | message shorter, no error | `961790e` |
| Over HTTP/2, a redirect from https to plain http is followed | a protected request goes on in the clear | `18eb4f7` |
| Over HTTP/2, the limit of redirects is never reached | thousands of requests to a server that loops | `0e47c78` |

The first two were carried for a few hours as port patches; the third did not apply to v5.1.0. Staying would have meant collecting backports. The branch also stops logging an error for each SSE event over HTTP/2.

## What changes

- 376 commits; about 10,000 lines added in `lib`, `include` and `CMakeLists.txt`.
- The AROS platform patch (`0001`) applies unchanged. The two backports are gone.
- Structures in the headers grew. Programs have to be compiled again; no API or ABI was frozen and there are no consumers.
- `build-aros.sh` fetches the exact commit and now stops when a port patch neither applies nor is already in the tree. Before, it went on without it.

## New port patch: control frames during a compressed send

`0002-ws-control-frame-is-not-part-of-a-deflate-drain.patch`. This is ours, not upstream's.

While a compressed message is still leaving, lws took any frame sent next for a continuation of it. The ping it sends by itself on a quiet timer (40 s by default here) went into the message as data: 8 bytes more, or the message cut in two. Those 8 bytes were recognized as the ping's timestamp. It explains the Autobahn failures in 12.2.10 and 12.2.15 to 12.2.18: with the patch, all of group 12 passes in both roles.

`port/tests/pmd-stress.py`, an independent client, with lws pinging each second:

| | Without the patch | With it |
|---|---|---|
| Linux, `v5.1-stable` | 3 of 3 runs fail | 3 of 3 pass, 5770 messages |
| Linux, upstream `main` at `e022948` | 3 of 3 fail | 3 of 3 pass, 4808 messages |
| AROS | fails after 61 messages | 1868 messages pass |

By the [qualification principle](../../docs/qualification.md) this is an additional contribution, not a condition of the port (LWS-1 in the [register](../../docs/upstream-defects.md)). Upstream candidate; not submitted.

Two failures on the way were the test program's: sending more than 2 MB at once, and a `Host` without the port.

## Requalification

Hosted x86_64, with patch 0002. No regression found, so W1 is not reopened. Raw results: [W1 checks](w2-evidence/w1-checks-repeated.txt), [api-tests](w2-evidence/api-tests-x86_64.txt), [Autobahn](w2-evidence/autobahn.txt).

| Check | v5.1.0 | This base |
|---|---|---|
| mbedTLS profiles apart | 8 of 8 | pass |
| WS and WSS with an independent peer | pass | pass |
| Served files (security) | 120 of 120 | pass |
| Descriptor default, 32 to 1024 MB | 12 of 12 | pass at the four sizes |
| Memory for a connection, both ends | WS 12 KB, WSS 96 KB | the same; all back 75 s after the last |
| Upstream api-tests | 145 pass, 6 fail, 57 not run | 161 pass, the same 6 fail, 57 not run |
| HTTP server, HTTP client | 46 of 46, 48 of 49 | 46 of 46, 49 of 49 |
| MQTT client | pass | pass |

The six api-test failures are not upstream's: they are the AROS limitations and the test condition listed in the [W1 evidence](W1-evidence.md).

Autobahn on AROS:

| Groups | Server | Client |
|---|---|---|
| 1 to 7, 10 | 2.10 fails | 2.10 fails |
| 9 | 54 of 54 | 54 of 54 |
| 12 | 90 of 90 | 90 of 90 |
| 13 | 108 of 126: 13.7 fails | 126 of 126 |

Both failures happen with unmodified upstream on Linux at the same commit (LWS-2 and LWS-4). The first client run of 12.1 to 12.3 reached its time limit before writing its report; it was repeated in three parts.

**m68k:** library, SDK and upstream programs build. With the test-only seed, WebSocket echo, wake-ups between tasks and WSS pass; as delivered lws still refuses to start without entropy. Everything said in the W1 evidence still holds: m68k is not qualified. TLS 1.2 alone, the memory measurements and the upstream tests were not repeated there.
