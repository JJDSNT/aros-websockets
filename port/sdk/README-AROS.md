# libwebsockets for AROS: static library SDK

Upstream libwebsockets, unchanged API, built for AROS with a small port layer.
See BUILD-INFO.txt for the exact upstream revision, AROS pair, port patches
and options. LICENSE is upstream's (MIT; some bundled parts carry their own
notices there).

This is a provisional W1 deliverable of the aros-websockets port: no API or
ABI freeze is implied.

## Build a program

    x86_64-aros-gcc -I$SDK/include prog.c -o prog \
        -L$SDK/lib -lwebsockets -lnet -lmbedtls -lmbedx509 -lmbedcrypto -lpthread

No other flag is needed. Keep `-lnet` before the mbedTLS archives: the AROS
SDK's `libmbedtls.a` also defines `SocketBase`, and if the linker takes it
from there, bsdsocket.library is never opened and the first socket call
faults. `-lnet` opens bsdsocket.library for the program
(`SocketBase`) at startup; the mbedTLS archives come with the AROS SDK.
`pkg-config --static libwebsockets` and CMake's `find_package(libwebsockets)`
are installed as well.

## What differs from Linux

- `poll()` is provided by the library (`<poll.h>` in this SDK) over
  `WaitSelect()`, for sockets only. Files and pipes cannot be polled.
- `lws_cancel_service()` from another task wakes the service task through an
  Exec signal. Create the context on the task that services it.
- Socket descriptors are numbered system-wide on AROS, so a busy system can
  hand a program numbers above lws' default table of 2560. Set
  `info.fd_limit_per_thread` (for example 256) to remove the dependence on the
  number.
- TLS: client only (WSS and HTTPS client, chain and name verified). The AROS
  SDK's mbedTLS has no server side, ALPN or file I/O; lws loads CA files
  itself. `libwebsockets.h` selects `mbedtls_aros_config.h`, included here.
- Name resolution goes through AROSTCP's `getaddrinfo()` and blocks the
  service loop while it runs.
- Not built: HTTP/3 and QUIC, spawn and CGI.

Known AROS defects that affect programs (clock steps of ~5 ms, hosted clock
on local time, 32-bit `time_t`, interface listing) are tracked in the
aros-websockets roadmap.
