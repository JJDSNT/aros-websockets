"""check-http.py HOST FILES CA HTTP_PORT HTTPS_PORT - drive lws-http with curl.

FILES is the directory the server publishes; CA verifies the https server as
peer.test. One line per check; exit 0 only if all hold.
"""
import concurrent.futures
import os
import re
import subprocess
import sys
import tempfile
import time

host, files, ca, plain, tls = sys.argv[1:6]
bad = 0


def curl(url, *args, timeout=40):
    p = subprocess.run(["curl", "-q", "-sS", "--max-time", str(timeout), "--noproxy", "*", "--cacert", ca,
                        "--resolve", f"peer.test:{plain}:{host}", "--resolve", f"peer.test:{tls}:{host}",
                        *args, url], capture_output=True)
    return p.returncode, p.stdout, p.stderr.decode(errors="replace").strip()


def check(what, ok, detail=""):
    global bad
    bad += not ok
    print(f"{'ok  ' if ok else 'FAIL'} {what}{'' if ok else ': ' + str(detail)[:200]}", flush=True)


def fnv(data):
    h = 2166136261
    for b in data:
        h = ((h ^ b) * 16777619) & 0xFFFFFFFF
    return h


big = open(os.path.join(files, "big.bin"), "rb").read()
index = open(os.path.join(files, "index.html"), "rb").read()
body = big[:300000]
want = f"len={len(body)} fnv={fnv(body):08x}\n".encode()
tmp = tempfile.NamedTemporaryFile()
tmp.write(body)
tmp.flush()

for name, base, args in (("http/1.1", f"http://peer.test:{plain}", ["--http1.1"]),
                         ("https/1.1", f"https://peer.test:{tls}", ["--http1.1"]),
                         ("h2", f"https://peer.test:{tls}", ["--http2"])):
    for _ in range(80):
        if curl(base + "/", *args, timeout=5)[0] == 0:
            break
        time.sleep(0.5)
    rc, out, err = curl(base + "/", *args, "-w", "%{http_version} %{http_code}")
    version = b"2 200" if name == "h2" else b"1.1 200"
    check(f"{name} index and protocol version", out == index + version, (rc, out[-60:], err))
    t = time.monotonic()
    rc, out, err = curl(base + "/big.bin", *args)
    check(f"{name} {len(big)} byte file intact", out == big, (rc, len(out), err))
    print(f"     {len(big) / 1e6 / (time.monotonic() - t):.1f} MB/s")
    rc, out, err = curl(base + "/big.bin", *args, "-r", "100000-100999", "-w", "%{http_code}")
    check(f"{name} range", out == big[100000:101000] + b"206", (rc, len(out), out[-3:], err))
    rc, out, err = curl(base + "/big.bin", *args, "-r", "-500", "-w", "%{http_code}")
    check(f"{name} last 500 bytes", out == big[-500:] + b"206", (rc, len(out), out[-3:], err))
    rc, out, err = curl(base + "/big.bin", *args, "-r", "9000000-", "-w", "%{http_code}", "-o", "/dev/null")
    check(f"{name} range past the end 416", out == b"416", (rc, out, err))
    rc, out, err = curl(base + "/big.bin", *args, "-I")
    etag = re.search(rb"(?i)^etag: *(\S+)", out, re.M)
    # over h2 lws leaves content-length out; RFC 9110 9.3.2 allows it
    length = re.search(rb"(?i)^content-length: *(\d+)", out, re.M)
    check(f"{name} HEAD: headers only, length right if given",
          b" 200" in out and out.endswith(b"\r\n\r\n") and
          (int(length[1]) == len(big) if length else name == "h2"), out)
    rc, out, err = curl(base + "/big.bin", *args, "-H", "If-None-Match: " + (etag[1].decode() if etag else ""),
                        "-w", "%{http_code}", "-o", "/dev/null")
    check(f"{name} If-None-Match gives 304", out == b"304", (etag, out, err))
    rc, out, err = curl(base + "/none", *args, "-w", "%{http_code}", "-o", "/dev/null")
    check(f"{name} missing file 404", out == b"404", (rc, out, err))
    rc, out, err = curl(base + "/post", *args, "--data-binary", "@" + tmp.name, "-H", "Expect:")
    check(f"{name} POST of {len(body)} bytes intact", out == want, (rc, out, err))
    if name != "h2":
        rc, out, err = curl(base + "/post", *args, "--data-binary", "@" + tmp.name, "-H", "Expect:",
                            "-H", "Transfer-Encoding: chunked")
        check(f"{name} chunked POST intact", out == want, (rc, out, err))
    events = b"".join(b"id: %d\ndata: event %d\n\n" % (i, i) for i in range(50))
    rc, out, err = curl(base + "/sse", *args, "-N")
    check(f"{name} 50 events in order", out == events, (rc, len(out), err))
    rc, out, err = curl(base + "/sse", *args, "-N", timeout=0.2)
    check(f"{name} client leaves an event stream", rc == 28 and events.startswith(out), (rc, err))
    with concurrent.futures.ThreadPoolExecutor(20) as ex:
        got = list(ex.map(lambda i: curl(base + ("/big.bin" if i % 2 else "/sse"), *args), range(20)))
    check(f"{name} 20 clients at once, files and events",
          all(g[1] == (big if i % 2 else events) for i, g in enumerate(got)), [(g[0], len(g[1]), g[2]) for g in got])
    rc, out, err = curl(base + "/big.bin", *args, "--limit-rate", "2M", "-o", "/dev/null", "-w", "%{size_download}")
    check(f"{name} slow reader", out == str(len(big)).encode(), (rc, out, err))

urls = [f"https://peer.test:{tls}/index.html"] * 10
p = subprocess.run(["curl", "-q", "-sS", "--http2", "--parallel", "--max-time", "30", "--cacert", ca, "--resolve",
                    f"peer.test:{tls}:{host}", *urls, "-w", "%{num_connects}\n"], capture_output=True)
check("h2 ten requests share a connection", p.stdout.count(index) == 10 and
      sum(int(x) for x in re.findall(rb"^(\d+)$", p.stdout, re.M)) <= 2, (p.returncode, p.stdout[-80:], p.stderr))
rc, out, err = curl(f"https://peer.test:{tls}/", "--http1.1", "--tls-max", "1.2", "-w", "%{http_code}")
check("https with TLS 1.2", out.endswith(b"200"), (rc, err))
rc, out, err = curl(f"https://peer.test:{tls}/", "--tls-max", "1.1", "--ciphers", "DEFAULT@SECLEVEL=0")
check("TLS 1.1 refused", rc != 0, out)
rc, out, err = curl(f"http://peer.test:{tls}/")
check("plain http on the https port gives no page", index not in out, out)
rc, out, err = curl(f"http://peer.test:{plain}/")
check("still serving after all that", out == index, (rc, err))
curl(f"http://peer.test:{plain}/quit")
curl(f"https://peer.test:{tls}/quit")
print(f"result={'ok' if not bad else 'fail'} bad={bad}")
sys.exit(bad != 0)
