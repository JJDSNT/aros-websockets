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
        -lmbedcrypto-lws -lpthread

`-lnet` opens bsdsocket.library for the program. `pkg-config --static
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

Known AROS defects that affect programs (clock steps of ~5 ms, hosted clock
on local time, 32-bit `time_t`) are tracked in the
aros-websockets roadmap.
