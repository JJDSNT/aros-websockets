#!/bin/sh
# run-autobahn.sh RUN_NAME client|server CASES - the Autobahn conformance suite
# (.work/peers/autobahn, unpacked from crossbario/autobahn-testsuite) against
# lws-echo on AROS. CASES: a comma list such as 1.*,2.* . The report goes to
# .work/runs/RUN_NAME.autobahn; prints a count of each verdict and the cases
# that did not pass. Exit 0 only when all cases ran and none failed.
# AB_EXCLUDE=upstream leaves out what upstream's own scripts/autobahn-test-*.sh
# do (2.10 2.11 12.3.1 12.3.2 12.4.* 12.5.*); by default all of CASES run.
# AB_LINUX=1 runs lws-echo on Linux instead (.work/build-linux-ws, the same lws
# source with extensions), to tell upstream's behaviour from the port's.
set -eu
here=$(CDPATH= cd -P -- "$(dirname -- "$0")" && pwd)
repo=$(dirname "$(dirname "$here")")
name=${1:?run name}; role=${2:?client or server}; cases=${3:?cases}
w="$repo/.work"; root="$w/peers/autobahn"; sdk="${LWS_SDK_DIR:-$w/sdk-x86_64}"
report="$w/runs/$name.autobahn"
cc=$(realpath -e "$HOME/aros-sdk/hosted-x86_64/current")/bin/x86_64-aros-gcc
t=$(mktemp -d); trap 'rm -rf "$t"' EXIT
[ "${AB_LINUX:-0}" = 1 ] ||
"$cc" -O2 -Wall -I"$sdk/include" -I"$sdk/include/mbedtls-lws" "$here/lws-echo.c" -o "$t/lws-echo" \
	-L"$sdk/lib" -lwebsockets -lnet -lmbedtls-lws -lmbedx509-lws -lmbedcrypto-lws -lz.static -lpthread
in="$root/tmp/$name"; mkdir -p "$in"
python3 - "$in/spec.json" "$role" "$cases" "$name" "${AB_EXCLUDE:-}" <<'P'
import json, sys
out, role, cases, name, ex = sys.argv[1:]
spec = {"outdir": f"/tmp/{name}/report", "cases": cases.split(","), "exclude-agent-cases": {},
        "exclude-cases": ["2.10", "2.11", "12.3.1", "12.3.2", "12.4.*", "12.5.*"] if ex == "upstream" else []}
if role == "client":
    spec["url"] = "ws://192.168.166.1:9001"
else:
    spec["servers"] = [{"agent": "lws-aros", "url": "ws://192.168.166.2:9001"}]
json.dump(spec, open(out, "w"))
P
ws="$here/peer-root.sh $root /opt/pypy/bin/wstest -s /tmp/$name/spec.json"
if [ "$role" = client ]; then
	host="exec $ws -m fuzzingserver"
	cmd='C:lws-echo client 192.168.166.1:9001 192.168.166.1 9001 lws-aros'
else
	host="python3 -I $here/wait-port.py 192.168.166.2 9001; $ws -m fuzzingclient; curl -s --noproxy '*' -m 5 http://192.168.166.2:9001/quit"
	cmd='C:lws-echo server 9001'
fi
rc=0
if [ "${AB_LINUX:-0}" = 1 ]; then
	b="${AB_LINUX_BUILD:-$w/build-linux-ws}"
	cc -O2 -Wall -I"$(sed -n 's/^CMAKE_HOME_DIRECTORY:[A-Z]*=//p' "$b/CMakeCache.txt")/include" -I"$b/include" "$here/lws-echo.c" -o "$t/lws-echo" \
		-L"$b/lib" -lwebsockets -lz -lpthread
	mkdir -p "$w/runs/$name/upper/out"
	unshare --user --map-current-user --keep-caps --mount --net sh -c '
		ip link set lo up; ip addr add 192.168.166.1/32 dev lo; ip addr add 192.168.166.2/32 dev lo
		sh -c "$1" > "$2/host.log" 2>&1 & h=$!
		$3 > "$2/upper/out/echo.log" 2>"$2/upper/out/echo.err"; sleep 1; kill $h 2>/dev/null; wait $h' \
		sh "$host" "$w/runs/$name" "$t/${cmd#C:}" || true
else
RUN_NET=1 RUN_HOST="$host" "$repo/port/run-aros.sh" "$name" "${AB_TIMEOUT:-600}" "$t/lws-echo" -- \
	"$cmd >SYS:out/echo.log *>SYS:out/echo.err" 2>/dev/null >/dev/null || rc=$?
fi
rm -rf "$report"; [ -d "$in/report" ] && mv "$in/report" "$report"; rm -rf "$in"
cat "$w/runs/$name/upper/out/echo.log" || true
python3 - "$report/index.json" <<'P'
import collections, json, sys
r = json.load(open(sys.argv[1]))["lws-aros"]
n = collections.Counter(c["behavior"] for c in r.values())
bad = {k: (c["behavior"], c["behaviorClose"]) for k, c in r.items()
       if c["behavior"] not in ("OK", "NON-STRICT", "INFORMATIONAL")
       or c["behaviorClose"] not in ("OK", "INFORMATIONAL")}
print(f"cases={len(r)} " + " ".join(f"{k}={v}" for k, v in sorted(n.items())))
for k, v in sorted(bad.items(), key=lambda x: [int(i) for i in x[0].split(".")]):
    print("  ", k, *v)
sys.exit(bool(bad) or not r)
P
exit $rc
