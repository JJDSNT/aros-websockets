"""check-http-client.py OUT WWW - judge the logs of run-http-client.sh."""
import os
import re
import sys

out, www = sys.argv[1:]
bad = 0


def check(what, ok, detail=""):
    global bad
    bad += not ok
    print(f"{'ok  ' if ok else 'FAIL'} {what}{'' if ok else ': ' + str(detail).strip()[:300]}")


def fnv(data):
    h = 2166136261
    for b in data:
        h = ((h ^ b) * 16777619) & 0xFFFFFFFF
    return h


def run(name):
    try:
        text = open(f"{out}/{name}.log", errors="replace").read()
    except OSError:
        return [], "no log"
    return re.findall(r"request=\d+ status=(\d+) len=(\d+) fnv=(\w+) end=(\w+) ?(.*)", text), text


def got(name, data, status=200, n=1):
    r, text = run(name)
    want = (str(status), str(len(data)), f"{fnv(data):08x}", "complete")
    return len(r) == n and all(x[:4] == want for x in r), text


def body(name):
    return open(os.path.join(www, name), "rb").read()


log = [l.split() for l in open(f"{out}/access.log")]
index, big = body("index.html"), body("big.bin")
chunked = body("chunked.shtml").replace(b'<!--#echo var="request_method" -->', b"GET")
sent = bytes(i * 7 % 251 for i in range(1000000))
for k, name, proto, port in (("p", "http", "HTTP/1.1", "9701"), ("s", "https/1.1", "HTTP/1.1", "9702"),
                             ("h", "h2", "HTTP/2.0", "9702")):
    check(f"{name} index", *got(k + "-index", index))
    check(f"{name} 3 MB intact", *got(k + "-big", big))
    check(f"{name} body without a length", *got(k + "-chunked", chunked))
    check(f"{name} empty body", *got(k + "-empty", b""))
    r, text = run(k + "-404")
    check(f"{name} 404", len(r) == 1 and r[0][0] == "404" and r[0][3] == "complete", text)
    check(f"{name} 10 requests of 3 MB at once", *got(k + "-many", big, n=10))
    f = os.path.join(www, "put", k)
    check(f"{name} upload of 1 MB intact", os.path.exists(f) and open(f, "rb").read() == sent and
          run(k + "-put")[0][0][0] == "201", (os.path.exists(f), run(k + "-put")[1]))
    check(f"{name} slow server", *got(k + "-slow", big))
    check(f"{name} redirect followed", *got(k + "-relative", index))
    r, text = run(k + "-stay")
    check(f"{name} redirect not followed when told so", len(r) == 1 and r[0][0] == "302", text)
    r, text = run(k + "-loop")
    n = sum(l[3] == "/loop" and l[0] == port and l[1] == proto for l in log)
    check(f"{name} redirect loop ends ({n} requests)", len(r) == 1 and r[0][3] != "complete" and n < 20, text)
    seen = {(l[1], l[2]) for l in log if l[0] == port and l[1] == proto}
    check(f"{name} nginx saw {proto}", (proto, "GET") in seen and (proto, "PUT") in seen, seen)
conns = {l[5] for l in log if l[1] == "HTTP/2.0" and l[3] == "/big.bin"}
check(f"h2 11 requests over {len(conns)} connections", len(conns) == 2, conns)
r, text = run("tohttps")
check("http to https without a CA is not trusted", r and r[0][3] == "error", text)
for k, name in (("tohttp-h1", "https/1.1"), ("tohttp", "h2")):
    r, text = run(k)
    check(f"{name} redirect to plain http refused", len(r) == 1 and "downgrade" in r[0][4], text)
for k, why in (("wrongca", "CA"), ("wrongname", "CN"), ("refused", "")):
    r, text = run(k)
    check(f"{k}: error", len(r) == 1 and r[0][0] == "0" and r[0][3] == "error" and why in r[0][4], text)
for k, status in (("short", None), ("never", "0"), ("stall", None), ("garbage", "0")):
    r, text = run("bad-" + k)
    check(f"{k} answer: not taken as complete", len(r) == 1 and r[0][3] != "complete" and
          status in (None, r[0][0]), text)
r, text = run("bad-bigheader")
check("60 KB header: an end, no crash", len(r) == 1, text)
check("body ended by the connection", run("bad-close")[0][:1] != [] and run("bad-close")[0][0][1] == "5000",
      run("bad-close")[1])
kept = [int(m) for f in os.listdir(out) if f.endswith(".log")
        for m in re.findall(r"memory_kept=(-?\d+)K", open(f"{out}/{f}", errors="replace").read())]
print(f"runs={len(kept)} most memory kept after one: {max(kept, default=0)}K")
print(f"result={'ok' if not bad else 'fail'} bad={bad}")
sys.exit(bool(bad))
