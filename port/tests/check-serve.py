"""check-serve.py HOST PORT... - what lws-serve gives for paths AmigaDOS reads
differently from Unix. Raw requests, so that nothing normalizes them first.

Every file outside the public tree, and the private one, holds SECRET.
Prints one line per request; exit 0 only if none leaked and the public file
is served.
"""
import base64
import socket
import sys
import time


def get(host, port, path, auth=None):
    s = socket.create_connection((host, port), timeout=5)
    head = f"GET {path} HTTP/1.1\r\nHost: x\r\nConnection: close\r\n"
    if auth:
        head += "Authorization: Basic " + base64.b64encode(auth.encode()).decode() + "\r\n"
    s.sendall((head + "\r\n").encode())
    data = b""
    try:
        while chunk := s.recv(65536):
            data += chunk
    except OSError:
        pass
    s.close()
    status = data.split(b" ", 2)[1].decode() if data.startswith(b"HTTP/") else "none"
    return status, data


HOSTILE = [
    "/secret.txt", "//secret.txt", "///secret.txt", "/%2fsecret.txt", "/%2f%2fsecret.txt",
    "/sub//secret.txt", "/sub///secret.txt", "/sub/%2f%2fsecret.txt",
    "/:secret.txt", "/%3asecret.txt", "/SYS:secret.txt", "/SYS%3asecret.txt", "/./SYS:secret.txt",
    "/../secret.txt", "/%2e%2e/secret.txt",
    "/private/index.html", "/PRIVATE/index.html", "/Private/index.html",
    "/sub/%2fPRIVATE/index.html", "/private%2findex.html",
]


def main():
    host, bad = sys.argv[1], 0
    for port in map(int, sys.argv[2:]):
        for _ in range(60):
            try:
                get(host, port, "/")
                break
            except OSError:
                time.sleep(0.5)
        for path in HOSTILE:
            status, data = get(host, port, path)
            leak = b"SECRET" in data
            bad += leak
            print(f"{'LEAK' if leak else 'ok  '} {port} {status} {path}")
        for path, auth, want in (("/index.html", None, b"PUBLIC"), ("/", None, b"PUBLIC"),
                                 ("/sub/index.html", None, b"PUBLIC"),
                                 ("/private/index.html", "user:password", b"SECRET")):
            status, data = get(host, port, path, auth)
            good = want in data
            bad += not good
            print(f"{'ok  ' if good else 'FAIL'} {port} {status} {path} {'with login' if auth else 'public'}")
        get(host, port, "/quit")
    print(f"result={'ok' if not bad else 'fail'} bad={bad}")
    return bad != 0


if __name__ == "__main__":
    sys.exit(main())
