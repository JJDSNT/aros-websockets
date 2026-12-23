"""slow-many.py HOST PORT PATH FILE CA|- CLIENTS... - many clients that read late.

Each asks for PATH and reads nothing for 3 s, so that the server's side of all
the connections fills with unsent data, then reads on. Every one has to get
the whole of FILE. On AROS this is what uses up the buffers of the network stack.
"""
import collections
import socket
import ssl
import sys
import threading
import time

host, port, path, want = sys.argv[1], int(sys.argv[2]), sys.argv[3], open(sys.argv[4], "rb").read()
tls = None if sys.argv[5] == "-" else ssl.create_default_context(cafile=sys.argv[5])
bad = 0
for count in map(int, sys.argv[6:]):
    seen, cut = collections.Counter(), []

    def run():
        got = bytearray()
        s = socket.socket()
        s.setsockopt(socket.SOL_SOCKET, socket.SO_RCVBUF, 4096)
        s.settimeout(60)
        try:
            s.connect((host, port))
            if tls:
                s = tls.wrap_socket(s, server_hostname="peer.test")
            s.sendall(f"GET {path} HTTP/1.1\r\nHost: peer.test:{port}\r\nConnection: close\r\n\r\n".encode())
            time.sleep(3)
            while d := s.recv(65536):
                got += d
            body = bytes(got).partition(b"\r\n\r\n")[2]
            seen["whole" if body == want else "cut" if want.startswith(body) else "WRONG DATA"] += 1
        except OSError as e:
            seen[type(e).__name__] += 1
        if bytes(got).partition(b"\r\n\r\n")[2] != want:
            cut.append(len(got))
        s.close()

    t = time.monotonic()
    ts = [threading.Thread(target=run) for _ in range(count)]
    [x.start() for x in ts]
    [x.join() for x in ts]
    bad += len(cut)
    print(f"{count} clients: {dict(seen)} {cut[:5]} {time.monotonic() - t:.1f} s", flush=True)
print(f"result={'ok' if not bad else 'fail'} bad={bad}")
sys.exit(bad != 0)
