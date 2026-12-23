# Register of upstream defects

Defects of libwebsockets itself, by the [qualification principle](qualification.md). None blocks acceptance. Base: `9710f89f8a` (`v5.1-stable`). Each was reproduced on Linux x86_64 with unmodified source at that commit, 2026-12-23. Evidence: [autobahn.txt](../AI_context/research/w2-evidence/autobahn.txt), [upstream-reference.txt](../AI_context/research/w2-evidence/upstream-reference.txt). The port has reported none upstream.

| Id | Kind | Defect | Consequence | In this port |
|---|---|---|---|---|
| LWS-1 | **integrity** | A ping lws sends by itself while a compressed message is still leaving goes into the message as data | The message arrives 8 bytes longer or cut in two, with no error at the sender. Needs permessage-deflate and large messages. Also in `main` at `e022948` | **corrected**, port patch 0002, an additional contribution |
| LWS-2 | conformance | A WebSocket server closes the connection when the client's list of extension offers is longer than 255 characters | That client cannot connect. Autobahn 13.7, 18 of 18 cases. Also in `main` | open |
| LWS-3 | conformance | A WebSocket server closes the connection when the same extension is offered twice and the first offer has no parameters | The same. RFC 7692 allows several offers. Also in `main` | open |
| LWS-4 | conformance | Of several pings that arrive together, only the first is answered. RFC 6455 allows answering only the most recent | A peer that waits for the last pong may take the connection for dead. Autobahn 2.10, client and server | open |
| LWS-5 | conformance, minor | After the close handshake the server sometimes leaves closing the TCP connection to the client | The connection lasts a little longer. An Autobahn remark on 2.5, 3.x and 7.3.6; the cases pass | open |

Corrected by moving to this base: three defects of v5.1.0, listed in the [change of base](../AI_context/research/W2-baseline.md).
