"""check-limits.py server|load HOST PORT [CA] | client PORT - peers that misbehave.

server: slow, silent and stalled clients, clients that leave half way, more
connections than fit, against lws-limits. While others stall, a well behaved
client has to be served.
load: many connections, and the memory they leave.
buffers: the send buffer of a connection alone and with others.
client: the WebSocket server for "lws-limits client"; each path fails its way.
"""
import base64
import hashlib
import os
import re
import socket
import ssl
import struct
import sys
import threading
import time

LINGER0 = struct.pack("ii", 1, 0)


def bad_server(port):
    def serve(c):
        req = b""
        while b"\r\n\r\n" not in req:
            d = c.recv(4096)
            if not d:
                return
            req += d
        n = req.split(b" ")[1]
        if n == b"/1":  # never answers the upgrade
            time.sleep(30)
        if n == b"/2":  # leaves instead of answering
            return c.close()
        key = re.search(rb"(?i)sec-websocket-key: *(\S+)", req)[1]
        acc = base64.b64encode(hashlib.sha1(key + b"258EAFA5-E914-47DA-95CA-C5AB0DC85B11").digest())
        head = (b"HTTP/1.1 101 Switching Protocols\r\nUpgrade: websocket\r\nConnection: Upgrade\r\n"
                b"Sec-WebSocket-Protocol: sink\r\nSec-WebSocket-Accept: " + acc + b"\r\n\r\n")
        if n == b"/3":  # half of the answer, then nothing
            c.sendall(head[:60])
            time.sleep(30)
        c.sendall(head)
        frame = b"\x82\x7f" + struct.pack(">Q", 100000)
        if n == b"/4":  # half a message, then silence: no pong either
            c.sendall(frame + b"x" * 50000)
            time.sleep(30)
        if n == b"/5":  # half a message, then a reset
            c.sendall(frame + b"x" * 50000)
            time.sleep(1)
            c.setsockopt(socket.SOL_SOCKET, socket.SO_LINGER, LINGER0)
        if n == b"/6":  # half a message, then an orderly end
            c.sendall(frame + b"x" * 50000)
        c.close()

    s = socket.create_server(("0.0.0.0", port), backlog=20)
    while True:
        threading.Thread(target=serve, args=(s.accept()[0],), daemon=True).start()


if sys.argv[1] == "client":
    bad_server(int(sys.argv[2]))

host, port = sys.argv[2], int(sys.argv[3])
tls = ssl.create_default_context(cafile=sys.argv[4]) if len(sys.argv) > 4 else None
bad = 0


def check(what, ok, detail=""):
    global bad
    bad += not ok
    print(f"{'ok  ' if ok else 'FAIL'} {what}  [{detail}]", flush=True)


def tcp(rcvbuf=0):
    s = socket.socket()
    if rcvbuf:
        s.setsockopt(socket.SOL_SOCKET, socket.SO_RCVBUF, rcvbuf)
    s.settimeout(60)
    s.connect((host, port))
    return s


def conn(rcvbuf=0):
    s = tcp(rcvbuf)
    return tls.wrap_socket(s, server_hostname="peer.test") if tls else s


def get(path, timeout=20):
    s = conn()
    s.settimeout(timeout)
    s.sendall(f"GET {path} HTTP/1.1\r\nHost: peer.test:{port}\r\nConnection: close\r\n\r\n".encode())
    r = b""
    try:
        while d := s.recv(65536):
            r += d
    except ssl.SSLEOFError:
        pass
    s.close()
    head, _, body = r.partition(b"\r\n\r\n")
    return head.split(b"\r\n")[0], body


def stat():
    m = re.search(rb"live=(\d+) ws=(\d+) free=(\d+)", get("/stat")[1])
    return int(m[1]), int(m[3]), int(m[2])


def settle(want, limit):
    """seconds until lws holds no more than want connections"""
    t = time.monotonic()
    while time.monotonic() - t < limit:
        if stat()[0] <= want:
            return round(time.monotonic() - t, 1)
        time.sleep(0.5)
    return None


def ended(s, limit):
    """seconds until the server ends the connection, None if it does not"""
    t = time.monotonic()
    try:
        while (left := t + limit - time.monotonic()) > 0:
            s.settimeout(left)
            if not s.recv(65536):
                return round(time.monotonic() - t, 1)
    except (TimeoutError, socket.timeout):
        return None
    except OSError:
        return round(time.monotonic() - t, 1)
    return None


def ws(proto, rcvbuf=0):
    s = conn(rcvbuf)
    s.sendall((f"GET / HTTP/1.1\r\nHost: peer.test:{port}\r\nUpgrade: websocket\r\nConnection: Upgrade\r\n"
               "Sec-WebSocket-Key: TQCdLq/UPoUkR9LC1I9dkg==\r\nSec-WebSocket-Version: 13\r\n"
               f"Sec-WebSocket-Protocol: {proto}\r\n\r\n").encode())
    r = b""
    while b"\r\n\r\n" not in r:
        r += s.recv(1)
    assert b" 101 " in r, r
    return s


def leave(s, reset):
    if reset:
        s.setsockopt(socket.SOL_SOCKET, socket.SO_LINGER, LINGER0)
    s.close()


def run_buffers():
    """what a connection may hold unsent: the stack's size or the port's"""
    def size():
        return int(re.search(rb"sndbuf=(\d+)", get("/stat")[1])[1])
    first = size()
    held = [socket.create_connection((host, port), 10) for _ in range(12)]
    time.sleep(1)
    print(f"sndbuf alone={first} with_12_more={size()}", flush=True)
    [s.close() for s in held]


def run_load():
    """320 connections, 40 at once, six times, with the memory after each.
    The stack may keep what it took (AROSTCP: up to 4 MB); what counts is that
    it does not go on growing. It is read a minute after the third and the
    sixth load, when closed connections (TIME_WAIT) are gone. run-limits.sh checks the program's own part."""
    size = len(get("/big.bin")[1])
    free0 = stat()[1]
    left = []
    for r in range(6):
        errs = []

        def run():
            try:
                for _ in range(4):
                    assert len(get("/part.bin", 60)[1]) == part
                    s = ws("flood")
                    s.settimeout(60)
                    for _ in range(10):
                        s.recv(65536)
                    s.close()
            except Exception as e:
                errs.append(repr(e))
        part = len(get("/part.bin")[1])
        ts = [threading.Thread(target=run) for _ in range(40)]
        [t.start() for t in ts]
        [t.join() for t in ts]
        check(f"load {r + 1}: 320 connections, 40 at once", not errs and size == 3000000, errs[:2])
        check(f"load {r + 1}: connections all gone", settle(base, 20) is not None)
        if r % 3 == 2:
            time.sleep(65)
            left.append(free0 - stat()[1])
    if free0:
        check("memory: no endless growth", left[1] - left[0] < 300, f"{left} KB not back after 3 and 6 loads")
        check("memory: within the stack's 4 MB", left[1] < 4096, f"{left[1]} KB")
        end = stat()[1]
        print(f"free at start and end: {free0} {end}", flush=True)


for _ in range(100):
    try:
        base = stat()[0]
        break
    except (OSError, TypeError):
        time.sleep(0.5)
get("/big.bin")
base, free0, _ = stat()
if sys.argv[1] == "buffers":
    run_buffers()
    get("/quit")
    sys.exit(0)
if sys.argv[1] == "load":
    run_load()
    get("/quit")
    print(f"result={'ok' if not bad else 'fail'} bad={bad}")
    sys.exit(bad != 0)
print(f"     at rest live={base} free={free0}K")

# all of these stall together, and a good client is served meanwhile
req = f"Host: peer.test:{port}\r\n".encode()
stalled = {"says nothing": [tcp() for _ in range(10)]}
if tls:
    half = [tcp() for _ in range(5)]
    for s in half:
        s.sendall(b"\x16\x03\x01\x02\x00\x01\x00\x01")
    stalled["half a TLS hello"] = half
stalled["half of the headers"] = [conn() for _ in range(5)]
for s in stalled["half of the headers"]:
    s.sendall(b"GET / HTTP/1.1\r\nHos")
stalled["half of a body"] = [conn() for _ in range(5)]
for s in stalled["half of a body"]:
    s.sendall(b"POST /post HTTP/1.1\r\n" + req + b"Content-Length: 1000\r\n\r\n" + b"x" * 500)
stalled["does not answer pings"] = [ws("sink") for _ in range(5)]
drip = conn()
readers = [conn(4096) for _ in range(5)]
for s in readers:
    s.sendall(b"GET /big.bin HTTP/1.1\r\n" + req + b"\r\n")
floods = [ws("flood", 4096) for _ in range(5)]
start = time.monotonic()
took = {}


def watch(name, s):
    took.setdefault(name, []).append(ended(s, 30))


def dripping():
    head = b"GET / HTTP/1.1\r\n" + req + b"X-Slow: " + b"y" * 200
    try:
        for b in head:
            drip.sendall(bytes([b]))
            time.sleep(0.5)
            if time.monotonic() - start > 30:
                break
        else:
            pass
        took["one header byte each half second"] = [None]
    except OSError:
        took["one header byte each half second"] = [round(time.monotonic() - start, 1)]


ts = [threading.Thread(target=watch, args=(n, s)) for n, l in stalled.items() for s in l]
ts.append(threading.Thread(target=dripping))
for t in ts:
    t.start()
slowest, low, n = 0, free0, 0
gone = gone_ws = None
while time.monotonic() - start < 45:
    t = time.monotonic()
    r = get("/index.html")
    slowest = max(slowest, time.monotonic() - t)
    n += r[0].endswith(b"200 OK")
    l, f, w = stat()
    low = min(low, f)
    if gone_ws is None and not w:
        gone_ws = round(time.monotonic() - start, 1)
    if gone is None and l <= base:
        gone = round(time.monotonic() - start, 1)
    time.sleep(0.3)
for t in ts:
    t.join()
for name, v in took.items():
    check(f"client that {name}: ended by the server" if name[0] in "sd" else f"{name}: ended by the server",
          all(x is not None for x in v) and max(v) <= 20, f"{min(x or 0 for x in v)} to {max(x or 99 for x in v)} s")
check("clients that never read a flood: ended by the server", gone_ws is not None, f"after {gone_ws} s")
check("clients that never read a file: ended by the server", gone is not None, f"after {gone} s")
check("good client served meanwhile", n > 20 and slowest < 2, f"{n} requests, slowest {slowest:.2f} s")
check("memory while they stall bounded", free0 - low < 12000, f"{free0 - low} KB at most")
for s in readers + floods + [drip] + [s for l in stalled.values() for s in l]:
    s.close()
print(f"     then live={stat()[0]}")

for reset in (True, False):
    how = "reset" if reset else "closed"
    for _ in range(15):
        s = conn(); s.sendall(b"GET /big.bin HTTP/1.1\r\n" + req + b"\r\n"); s.recv(20000); leave(s, reset)
        s = conn(); s.sendall(b"POST /post HTTP/1.1\r\n" + req + b"Content-Length: 900000\r\n\r\n" + b"x" * 30000); leave(s, reset)
        s = ws("sink"); s.sendall(b"\x82\xff" + struct.pack(">Q", 100000) + b"\0\0\0\0" + b"x" * 30000); leave(s, reset)
        s = ws("flood"); s.recv(40000); leave(s, reset)
        s = tcp(); s.sendall(b"\x16\x03\x01\x02\x00\x01" if tls else b"GET /"); leave(s, reset)
    t = settle(base, 20)
    check(f"75 connections {how} half way through: all let go", t is not None, f"{t} s")

many, refused = [], 0
for _ in range(160):
    try:
        s = socket.socket(); s.settimeout(0.5); s.connect((host, port)); many.append(s)
    except OSError:
        refused += 1
time.sleep(1)
for s in many:
    s.close()
t = None
end = time.monotonic() + 30
while time.monotonic() < end and t is None:
    try:
        t = settle(base, 20)
    except (OSError, TypeError):
        time.sleep(0.5)
check("160 connections where 120 fit: serves again", t is not None, f"{len(many)} connected, back after {t} s")

get("/quit")
print(f"result={'ok' if not bad else 'fail'} bad={bad}")
sys.exit(bad != 0)
