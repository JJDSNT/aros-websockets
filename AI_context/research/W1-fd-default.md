# W1 — default for `fd_limit_per_thread` on AROS (design input)

Owner note (ISSUE-0002): prefer an adaptive default based on the memory available at context creation, the cost per descriptor, the effective AROS TCP/IP and socket limits, and lower and upper bounds. Explicit application configuration and upstream API semantics must be kept. Review the existing lws sizing mechanisms first.

Status: **implemented on 2026-12-23** (`port/aros/src/lws-aros-fdlimit.c`): free memory / 8 / 10 KB / service threads, plus what lws needs itself, from 6 connections to 2560 entries. Tables are always sized to a count on AROS. Results in [W1-evidence.md](W1-evidence.md). The text below is the design input.

## What lws already does (v5.1.0)

- `info.fd_limit_per_thread == 0`: `max_fds` comes from `sysconf(_SC_OPEN_MAX)`, or 2560 when that returns −1, as on AROS. The fds table and the fd → wsi lookup are indexed by descriptor **number** up to `max_fds` (`lib/core/context.c` ~1470, `lib/plat/unix/unix-fds.c`).
- `info.fd_limit_per_thread = N`: the "small lookup scheme" (`max_fds_unrelated_to_ulimit`). The tables are sized to N entries, lookups walk the table, and descriptor numbers are unbounded. N is raised to at least `LWS_FD_LIMIT_INTERNAL`. The header recommends `LWS_FD_LIMIT_PER_THREAD_MIN + n`, with n the connections the application means to hold.
- `lws_context_info_defaults()`, upstream's helper for small clients, already picks the small scheme with `LWS_FD_LIMIT_PER_THREAD_MIN + 6`.
- Values derived from the limit:
  - the http header pool (`max_http_header_pool`), up to 4 per fd;
  - `max_http_header_pool_per_mux`;
  - the peer-limits hash (`/16`).

  Allocated up front: `sizeof(struct lws_pollfd)` × limit (fds table) and the lookup table. Header pool entries and wsi are allocated on demand.

## AROS facts that bear on it

- Descriptor numbers are system-wide (fd.library, AROS-CRT-2). A numeric `max_fds` is therefore not a per-program budget. With the default scheme, any program fails once other tasks push numbers past 2560 (W0, fd-3 and fd-4). **On AROS only the small scheme is sound**, whatever the default value is.
- AROSTCP's descriptor table grows on demand up to 0xFFC0. 4000 sockets were opened in one task in W0.
- The effective TCP/IP limit is the mbuf pool, not the descriptor count. `mbconf.maxmem` is 4096 KB on x86_64 and 1024 KB on m68k. `mb_autosize()` raises it by MTU, capped at **1/8 of free memory** (`kern/uipc_mbuf.c`, AROS `37ec9a91d0`). It is shared by every socket in the system and limits data in flight, not idle connections: 1000 idle WebSocket connections ran in W0.
- Measured cost in W0: ~9.3 KiB of system memory per open WebSocket connection (lws state, 1 KiB echo buffers, AROSTCP socket state), hosted x86_64.

## Proposal (to evaluate in W1)

1. Hook: when `info.fd_limit_per_thread == 0`, the AROS platform supplies a value before lws derives its tables. This takes one guarded line in `context.c` and the computation in the port layer. A nonzero value from the application is used unchanged, so the upstream semantics hold.
2. Value: `clamp(LWS_FD_LIMIT_PER_THREAD_MIN + AvailMem(MEMF_ANY) / D / cost_per_conn, low, high)` per service thread. D follows AROSTCP's own fraction (1/8) unless measurement suggests otherwise. `cost_per_conn` is taken from measurements per role, not from the 9.3 KiB WS echo figure alone.
3. Bounds: the low bound keeps a client usable on a small machine (upstream's helper uses MIN + 6). The high bound keeps the walked lookup cheap, since lookups are linear in the small scheme: measure the service cost at 256, 1024 and 4096 before choosing.
4. Qualification: hosted x86_64 under several memory sizes (`AROSBootstrap --memsize`), and m68k once a qualified pair exists. Record the value chosen, connections reached and failure mode at each size.
5. Visibility: log the chosen value at context creation (info level), so the default is never a surprise.

Open questions: whether the value should consider memory that other programs will need later (a one-time snapshot at creation); per-thread or per-context split when `count_threads > 1`; the cost of the linear lookup at the high bound.
