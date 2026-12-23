"""Independent WebSocket peer for the AROS port checks (Python websockets).

    peer.py --lib DIR server PORT [--tls CERT KEY]
        Echo every message on 0.0.0.0:PORT; exit after the first connection
        closes, printing how many messages it echoed.
    peer.py --lib DIR client URI COUNT SIZE [--retry SECONDS] [--ca FILE --name NAME]
        Connect (retrying until the server listens), send COUNT patterned
        binary messages of SIZE bytes one at a time and check every echo.

The pattern is the one lws-peer.c uses: byte i of message n is
(n * 31 + i * 7) & 0xff. Prints one result= line; exit 0 only on success.
DIR holds the unpacked websockets wheel (no installation).
"""
import argparse
import asyncio
import ssl
import sys
import time


def pattern(n, size):
    return bytes((n * 31 + i * 7) & 0xFF for i in range(size))


async def serve(args, websockets):
    done = asyncio.get_running_loop().create_future()
    stats = {"echoed": 0, "connections": 0}

    async def echo(ws):
        stats["connections"] += 1
        try:
            async for message in ws:
                await ws.send(message)
                stats["echoed"] += 1
        except websockets.ConnectionClosed:
            pass
        if not done.done():
            done.set_result(None)

    context = None
    if args.tls:
        context = ssl.SSLContext(ssl.PROTOCOL_TLS_SERVER)
        context.load_cert_chain(args.tls[0], args.tls[1])
    async with websockets.serve(echo, "0.0.0.0", args.port, ssl=context,
                                max_size=None):
        print(f"listening port={args.port} tls={int(bool(args.tls))}", flush=True)
        try:
            await asyncio.wait_for(done, args.timeout)
        except asyncio.TimeoutError:
            print(f"result=fail role=server reason=timeout "
                  f"connections={stats['connections']} echoed={stats['echoed']}",
                  flush=True)
            return 1
    print(f"result=ok role=server connections={stats['connections']} "
          f"echoed={stats['echoed']}", flush=True)
    return 0


def tls_options(args):
    """wss:// client: verify the chain against --ca and the name --name, with
    exactly the TLS version asked for."""
    if not args.ca:
        return {}
    context = ssl.create_default_context(cafile=args.ca)
    if args.tls_version:
        version = {"1.2": ssl.TLSVersion.TLSv1_2, "1.3": ssl.TLSVersion.TLSv1_3}[args.tls_version]
        context.minimum_version = context.maximum_version = version
    return {"ssl": context, "server_hostname": args.name}


async def connect(args, websockets):
    deadline = time.monotonic() + args.retry
    while True:
        try:
            return await websockets.connect(args.uri, max_size=None,
                                            open_timeout=20, **tls_options(args))
        except (OSError, asyncio.TimeoutError, websockets.InvalidHandshake):
            if time.monotonic() > deadline:
                raise
            await asyncio.sleep(0.5)


async def exchange(ws, args):
    matched = 0
    for n in range(args.count):
        data = pattern(n, args.size)
        await ws.send(data)
        if await ws.recv() != data:
            break
        matched += 1
    return matched


async def client(args, websockets):
    # --parallel N: N connections, all open before any message is sent
    conns = [await connect(args, websockets) for _ in range(args.parallel)]
    tls = conns[0].transport.get_extra_info("ssl_object")
    start = time.monotonic()
    try:
        matched = await asyncio.gather(*(exchange(ws, args) for ws in conns))
    finally:
        await asyncio.gather(*(ws.close() for ws in conns))
    total, want = sum(matched), args.count * args.parallel
    tag = "" if args.parallel == 1 else f" parallel={args.parallel}"
    print(f"result={'ok' if total == want else 'fail'} role=client "
          f"matched={total} count={want} size={args.size}{tag} "
          f"tls={tls.version() if tls else 0} "
          f"elapsed_ms={(time.monotonic() - start) * 1000:.0f}", flush=True)
    return 0 if total == want else 1


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--lib", required=True)
    sub = parser.add_subparsers(dest="role", required=True)
    s = sub.add_parser("server")
    s.add_argument("port", type=int)
    s.add_argument("--tls", nargs=2, metavar=("CERT", "KEY"))
    s.add_argument("--timeout", type=float, default=120)
    c = sub.add_parser("client")
    c.add_argument("uri")
    c.add_argument("count", type=int)
    c.add_argument("size", type=int)
    c.add_argument("--retry", type=float, default=60)
    c.add_argument("--parallel", type=int, default=1)
    c.add_argument("--ca", help="wss: the CA to verify the server against")
    c.add_argument("--name", help="wss: the name the certificate must carry")
    c.add_argument("--tls-version", choices=("1.2", "1.3"))
    args = parser.parse_args()

    sys.path.insert(0, args.lib)
    import websockets
    import websockets.asyncio.client
    import websockets.asyncio.server

    websockets.serve = websockets.asyncio.server.serve
    websockets.connect = websockets.asyncio.client.connect
    run = serve if args.role == "server" else client
    return asyncio.run(run(args, websockets))


if __name__ == "__main__":
    sys.exit(main())
