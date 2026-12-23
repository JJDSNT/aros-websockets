"""pmd-stress.py --lib DIR URI SECONDS [SEED [PINGS]] - echo of large compressed messages.

Sends messages of 60 to 200 KB, of varying compressibility, to an echo server
that has permessage-deflate and compares each echo, several under way at once
and with a small receive buffer read late, so that the server's socket fills
and its sends are partial. With PINGS, that many pings follow each message, so that
pongs are owed as well. Run lws-echo with LWS_ECHO_PING=1, so that its own pings
fall due while a message is still leaving. Python websockets is the independent end. Prints result= and, on failure, what differed.
"""
import itertools
import os
import queue
import random
import socket
import sys
import threading
import time
from urllib.parse import urlsplit

sys.path.insert(0, sys.argv[2])
from websockets.sync.client import connect  # noqa: E402

uri, seconds = sys.argv[3], float(sys.argv[4])
rng = random.Random(int(sys.argv[5]) if len(sys.argv) > 5 else 1)
words = [bytes(rng.randrange(97, 123) for _ in range(rng.randrange(2, 12))) for _ in range(3000)]
pings = int(sys.argv[6]) if len(sys.argv) > 6 else 0
serial = itertools.count()
end, n, total = time.monotonic() + seconds, 0, 0


def message():
    size = rng.choice((65536, 131072, rng.randrange(60000, 200000)))
    kind = rng.randrange(3)
    if kind == 0:
        m = b" ".join(rng.choices(words, k=size // 6))
    elif kind == 1:
        m = rng.randbytes(size)
    else:
        m = rng.randbytes(300) * (size // 300 + 1)
    return m[:size].ljust(size, b".")


u = urlsplit(uri)
sock = socket.socket()
sock.setsockopt(socket.SOL_SOCKET, socket.SO_RCVBUF, 8192)
sock.connect((u.hostname, u.port))
sent = queue.Queue(maxsize=5)


def sender(ws):
    try:
        while time.monotonic() < end:
            m = message()
            sent.put(m)
            ws.send(m)
            for _ in range(pings):
                ws.ping(b"PING%06d" % next(serial))
    except Exception:  # the receiver reports it
        pass
    sent.put(None)


with connect(uri, sock=sock, compression="deflate", max_size=None) as ws:
    assert ws.protocol.extensions, "no permessage-deflate"
    threading.Thread(target=sender, args=(ws,), daemon=True).start()
    while (m := sent.get()) is not None:
        try:
            got = ws.recv(timeout=20)
        except Exception as e:  # the connection is part of what is tested
            print(f"result=fail messages={n} size={len(m)} error={e!r}")
            os._exit(1)
        if got != m:
            at = next((i for i, (a, b) in enumerate(zip(got, m)) if a != b), min(len(got), len(m)))
            print(f"result=fail messages={n} size={len(m)} got={len(got)} differs_at={at} there={bytes(got[at:at + 16])!r}")
            sys.stdout.flush()
            os._exit(1)
        n += 1
        total += len(m)
        if n % 8 == 0:
            time.sleep(0.02)
print(f"result=ok messages={n} megabytes={total // 1000000}")
