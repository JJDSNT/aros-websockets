# AROSTCP address conflict detection and the first connection

Evidence for AROS-NET-7, AROS-NET-8 and AROS-NET-9 ([roadmap](../../../../../docs/roadmap.md#known-aros-defects-to-fix-later)). Kept for an independent investigation and fix in AROSTCP. Nothing here is fixed by the port.

Setup: hosted-x86_64 pair `2026-12-12-37ec9a91d0-image` (AROS `37ec9a91d0`), booted by `port/run-aros.sh` with `RUN_NET=1`. The guest is on a tap `aros0` in a private network namespace: AROS is 192.168.166.2 on `tap.device`, the host 192.168.166.1. The guest script runs `startnet` and then, with no wait, `lws-peer client` against a Python echo server on the host. The host captured with `tcpdump -i aros0 -n -tt` (capture 2 also used `-e`). Timestamps are host UTC epoch seconds.

| File | What |
|---|---|
| `capture-1.log` | First capture (run `net-arp-1`). It ends at 223.23, before the second announcement was due (~223.35), so it cannot show that announcement |
| `capture-2.log` | Longer capture (run `net-arp-2`): 20 s wait, then a second connection |
| `capture-*-c1.log`, `capture-*-c2.log` | The AROS client results: first and second connection of the boot |
| `capture-*-manifest.txt` | Pair, image and the sha256 of every input file |

Capture 2, AROS side:

| Time | Event |
|---|---|
| ~864.9 | `connect()`: SYN dropped in `ip_output()`, because the source address is tentative |
| 864.57, 866.46, 868.40 | ARP probes, `who-has .2 tell 0.0.0.0` (1.89 s and 1.94 s apart) |
| ~865.9, ~867.9 | SYN retransmissions at RTO 1 s and 2 s: dropped as well (not on the wire) |
| 870.51 | First announcement (2.11 s after the last probe): the address is ready |
| 871.945 | Third retransmission (connect + 1 + 2 + 4 s): ARP for .1, SYN, handshake. `elapsed_ms=7010` |
| 872.60 | Second announcement (2.09 s after the first) |
| 891.32 | Second connection of the boot: `elapsed_ms=4` |

The ~7.0 s is the same in every boot measured (7004, 7010, 7012 ms), although the probe spacing is random. The source (AROS `37ec9a91d0`) explains it:

- `bsdsocket/netinet/ip_output.c` (~line 430) drops a packet from a tentative address: "a TCP SYN is sent again once it is ready".
- `bsdsocket/netinet/tcp_subr.c` (~line 742): the initial RTO is `tcp_rttdflt`, 1 s, and a SYN is resent after 1, 2, 4 s.
- `bsdsocket/net/sana2arp.c` `arp_dad_*`, `sana2arp.h` `ARP_DAD_*`: RFC 5227 constants, 3 probes, 2 announcements.
- `S/startnet` only runs `AROSTCP` and `WaitForPort AROSTCP`.
