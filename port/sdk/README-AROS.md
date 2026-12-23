# libwebsockets for AROS: static library SDK

Upstream libwebsockets, unchanged API, built for AROS with a small port layer.
See BUILD-INFO.txt for the exact upstream revision, AROS pair, port patches
and options. LICENSE is upstream's (MIT; some bundled parts carry their own
notices there).

This is a provisional W1 deliverable of the aros-websockets port: no API or
ABI freeze is implied.

## Build a program

    x86_64-aros-gcc -I$SDK/include -I$SDK/include/mbedtls-lws prog.c -o prog \
        -L$SDK/lib -lwebsockets -lnet -lmbedtls-lws -lmbedx509-lws \
        -lmbedcrypto-lws -lz.static -lpthread

`-lnet` opens bsdsocket.library for the program. `-lz.static` is the AROS SDK's
zlib, needed only if you use permessage-deflate (about 90 KB more). `pkg-config --static
libwebsockets` and CMake's `find_package(libwebsockets)` are installed as well.

The `-lws` archives are the AROS port of mbedTLS built with TLS client and
server; do not replace them with the AROS SDK's `-lmbedtls`, which is client
only and has other structure layouts. Mixing the two is refused when compiling
or linking. For the same reason, a program cannot also link a library built on
the AROS SDK's mbedTLS (libssh, for example) unless it is rebuilt with this
profile.

If your program names files the Unix way (`./file`, `/volume/file`), add
`-nix`, AROS' own option for that. The library works with and without it.

## What differs from Linux

- `poll()` is provided by the library (`<poll.h>` in this SDK) over
  `WaitSelect()`, for sockets only. Files and pipes cannot be polled.
- `lws_cancel_service()` from another task wakes the service task through an
  Exec signal. Create the context on the task that services it.
- `info.fd_limit_per_thread = 0` sizes a context from the free memory: about
  one connection for each 80 KB free, 2560 at most. A value you set is used as
  it is. Set one if you serve TLS on a small machine: a TLS connection takes
  about 48 KB, a plain WebSocket one about 6 KB.
- The network stack keeps about 5 KB for a closed connection for a minute.
- Create, service and close a context on one task. bsdsocket.library ties
  sockets to the task that opened them, so several service threads on one
  context do not work.
- Served files: a URL that holds `:` is refused (it would name another volume),
  and a protected mount stays protected whatever the case of the URL.
- TLS: client and server, TLS 1.2 and 1.3. A renewed certificate is not noticed
  by itself (no `lws_dir_notify`): call `lws_tls_cert_updated()`.
- A system without an entropy source, as an emulated Amiga without one, cannot
  create a context: the library refuses to run on weak random numbers.
- On a slow 68k a TLS handshake can take tens of seconds. Raise `timeout_secs`,
  `connect_timeout_secs` and `timeout_secs_ah_idle` in the creation info.
- No Unix domain sockets, and stdin cannot be adopted into the event loop.
- Name resolution goes through AROSTCP's `getaddrinfo()` and blocks the
  service loop while it runs.
- Not built: HTTP/3 and QUIC, spawn and CGI.

## Worth knowing on any system

These are lws' own rules, the same on Linux.

- MQTT: the ping that keeps a connection alive follows
  `retry_and_idle_policy` (300 s by default), not `keep_alive`. Set
  `secs_since_valid_ping` below `keep_alive`, or the broker drops an idle client.
- HTTP client: lws waits 30 s for a response to begin, and sets no limit once it
  has begun. Keep a deadline of your own, with `lws_sul_schedule()`: checking the
  clock around `lws_service()` is not enough, because it may sleep past it.
- Send large WebSocket messages in fragments. lws closes the connection when
  more than 2 MB is waiting for the socket.
- WebSocket server: a client whose list of extension offers is longer than 255
  characters, or that offers the same extension twice, may be refused.
- WebSocket: when several pings arrive together, only the first is answered. Do
  not judge a connection by the pong to one particular ping.
- `host` in the client connect info is sent as it is: add `:port` when the port
  is not the usual one.

Known AROS defects that affect programs (clock steps of ~5 ms, hosted clock
on local time, 32-bit `time_t`) are tracked in the
aros-websockets roadmap.
