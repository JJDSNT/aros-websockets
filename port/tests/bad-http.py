"""bad-http.py PORT - a server that misbehaves on purpose, by path.

/short: promises 1000 bytes, sends 100 and closes. /never: accepts and says
nothing. /stall: sends half of the body and stops. /garbage: not http.
/bigheader: a 60 KB header. /close: no length, body ends with the connection.
"""
import socket
import sys
import threading
import time


def serve(c):
    req = b""
    while b"\r\n\r\n" not in req:
        d = c.recv(4096)
        if not d:
            return c.close()
        req += d
    path = req.split(b" ")[1]
    ok = b"HTTP/1.1 200 OK\r\nContent-Type: text/plain\r\n"
    if path == b"/short":
        c.sendall(ok + b"Content-Length: 1000\r\n\r\n" + b"x" * 100)
    elif path == b"/never":
        time.sleep(60)
    elif path == b"/stall":
        c.sendall(ok + b"Content-Length: 1000\r\n\r\n" + b"x" * 500)
        time.sleep(60)
    elif path == b"/garbage":
        c.sendall(b"\x00\xff\x13 this is not http\r\n\r\n" * 20)
    elif path == b"/bigheader":
        c.sendall(ok + b"X-Big: " + b"y" * 60000 + b"\r\nContent-Length: 2\r\n\r\nok")
    elif path == b"/close":
        c.sendall(ok + b"Connection: close\r\n\r\n" + b"z" * 5000)
    c.close()


s = socket.create_server(("0.0.0.0", int(sys.argv[1])), backlog=50)
while True:
    threading.Thread(target=serve, args=(s.accept()[0],), daemon=True).start()
