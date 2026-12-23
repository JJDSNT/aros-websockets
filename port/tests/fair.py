"""fair.py HOST PORT PATH CLIENTS SECONDS - does a big download hold up others?

CLIENTS connections download PATH over and over; meanwhile a small request goes
out again and again. Prints how long the small one waited and the throughput.
"""
import socket
import sys
import threading
import time

host, port, path, clients, seconds = sys.argv[1], int(sys.argv[2]), sys.argv[3], int(sys.argv[4]), float(sys.argv[5])
end = time.monotonic() + seconds
total, failed, waits = [0], [0], []


def get(p, count=None):
    s = socket.socket()
    s.settimeout(40)
    buf = bytearray(1 << 20)
    n = 0
    try:
        s.connect((host, port))
        s.sendall(f"GET {p} HTTP/1.1\r\nHost: peer.test:{port}\r\nConnection: close\r\n\r\n".encode())
        while k := s.recv_into(buf):
            n += k
            if count:
                count[0] += k
            if count and time.monotonic() > end + 1:
                break
    except OSError:
        failed[0] += 1
    s.close()
    return n


def big():
    while time.monotonic() < end:
        get(path, total)


total[0] = 1
ts = [threading.Thread(target=big) for _ in range(clients)]
[t.start() for t in ts]
time.sleep(0.5)
while time.monotonic() < end:
    t = time.monotonic()
    get("/index.html")
    waits.append(time.monotonic() - t)
    time.sleep(0.05)
[t.join() for t in ts]
waits.sort()
print(f"small requests {len(waits)}: median {waits[len(waits) // 2] * 1000:.0f} ms, worst {waits[-1] * 1000:.0f} ms; "
      f"{total[0] / seconds / 1e6:.0f} MB/s; failed {failed[0]}")
