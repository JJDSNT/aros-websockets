# Register of upstream defects

Defects of libwebsockets itself, by the [qualification principle](qualification.md). None blocks acceptance. Base: `9710f89f8a` (`v5.1-stable`). Each was reproduced on Linux x86_64 with unmodified source at that commit, 2026-12-23. Evidence: [autobahn.txt](../AI_context/research/w2-evidence/autobahn.txt), [upstream-reference.txt](../AI_context/research/w2-evidence/upstream-reference.txt). The port has reported none upstream.

| Id | Kind | Defect | Consequence | In this port |
|---|---|---|---|---|
| LWS-1 | **integrity** | A ping lws sends by itself while a compressed message is still leaving goes into the message as data | The message arrives 8 bytes longer or cut in two, with no error at the sender. Needs permessage-deflate and large messages | corrected, patch 0002 |
| LWS-2 | conformance | A WebSocket server closes the connection when the client's list of extension offers is longer than 255 characters | That client cannot connect. Autobahn 13.7, 18 of 18 cases | corrected, patch 0003 |
| LWS-3 | conformance | A WebSocket server closes the connection when the same extension is offered twice and the first offer has no parameters | The same. RFC 7692 allows several offers | corrected, patch 0003 |
| LWS-4 | conformance | Of several pings that arrive together, the first is answered. RFC 6455 allows a single pong, but for the most recent | A peer that waits for the last pong may take the connection for dead | corrected, patch 0004. Autobahn 2.10 still fails: it wants a pong for every ping, more than the RFC asks |
| LWS-5 | conformance, minor | After the close handshake the server sometimes leaves closing the TCP connection to the client | The connection lasts a little longer. An Autobahn remark on 2.5, 3.x and 7.3.6; the cases pass | open: no practical effect found, and the closing sequence is delicate to change |
| LWS-6 | **availability** | A file is sent over HTTP for as long as the socket takes it, without a turn for anyone else | While one client reads a large file fast, the server answers nobody. On Linux one download made a small request wait 6.6 s; on AROS waiting clients ran into their time limit and were cut off | corrected, patch 0005: a turn ends after 2 ms. Costs about 4% of the throughput |

LWS-1 to LWS-4 and LWS-6 are also in upstream's `main` at `e022948` (LWS-1 to 3 by test, LWS-4 and 6 by reading the code). The corrections are additional contributions of the port. They are candidates for upstream; none was submitted.

Corrected by moving to this base: three defects of v5.1.0, listed in the [change of base](../AI_context/research/W2-baseline.md).
