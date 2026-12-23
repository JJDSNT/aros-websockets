#!/bin/sh
# run-accept.sh RUN_NAME - the acceptance checks of W1 for hosted x86_64, to be
# repeated when the base (lws, the pair, the mbedTLS profile) changes: profile
# isolation, WS and WSS with an independent peer, served files, descriptor
# default at four memory sizes, memory. Runs them at the same time; prints one
# line for each. The upstream suite is apart: run-ctest-aros.py.
set -eu
here=$(CDPATH= cd -P -- "$(dirname -- "$0")" && pwd)
repo=$(dirname "$(dirname "$here")")
name=${1:?run name}
w="$repo/.work"; sdk="$w/sdk-x86_64"; log="$w/runs/$name.accept"; mkdir -p "$log"
cc=$(realpath -e "$HOME/aros-sdk/hosted-x86_64/current")/bin/x86_64-aros-gcc
t=$(mktemp -d); trap 'rm -rf "$t"' EXIT
for p in fd-default mem-probe; do
	"$cc" -O2 -Wall -I"$sdk/include" -I"$sdk/include/mbedtls-lws" "$here/$p.c" -o "$t/$p" -L"$sdk/lib" \
		-lwebsockets -lnet -lmbedtls-lws -lmbedx509-lws -lmbedcrypto-lws -lz.static -lpthread
done
"$cc" -O2 "$here/tcp-mem.c" -o "$t/tcp-mem" -lnet
mkdir "$t/certs"; "$here/make-certs.sh" "$t/certs" >/dev/null 2>&1
say() { if [ "$2" = 0 ]; then echo "ok   $1"; else echo "FAIL $1"; fi; }
job() { what=$1; f=$2; shift 2; rc=0; "$@" > "$log/$f" 2>&1 || rc=$?; say "$what" $rc; }

descriptors() {
	RUN_MEMSIZE=$1 "$repo/port/run-aros.sh" "$name-fd$1" 90 "$t/fd-default" -- \
		'C:fd-default 0 >SYS:out/a.log *>SYS:out/a.err' 'C:fd-default 4000 >SYS:out/b.log *>SYS:out/b.err' \
		'C:fd-default 20 >SYS:out/c.log *>SYS:out/c.err'
	cat "$w/runs/$name-fd$1"/upper/out/[abc].log
	[ "$(cat "$w/runs/$name-fd$1"/upper/out/[abc].log | grep -c '^ok:')" = 3 ]
}
memory() {
	RUN_FILES="$t/certs/server.pem:certs/server.pem $t/certs/server.key:certs/server.key $t/certs/ca.pem:certs/ca.pem" \
	"$repo/port/run-aros.sh" "$name-mem" 170 "$t/mem-probe" "$t/tcp-mem" -- \
		'C:mem-probe 0 5 >SYS:out/none.log *>SYS:out/none.err' \
		'C:mem-probe 50 8 >SYS:out/ws.log *>SYS:out/ws.err' \
		'C:mem-probe 50 8 SYS:certs/server.pem SYS:certs/server.key SYS:certs/ca.pem >SYS:out/wss.log *>SYS:out/wss.err' \
		'C:tcp-mem 0 0 75 >SYS:out/after.log'
	rm -f "$w/runs/$name-mem/inputs/certs/server.key"
	cd "$w/runs/$name-mem/upper/out"
	for f in none ws wss after; do echo "== $f"; cat $f.log; done
	python3 -I - <<'P'
import re
def rows(f): return [tuple(map(int, m)) for m in re.findall(r"per_connection=(-?\d+)B after=(-?\d+)K", open(f).read())]
none, ws, wss = rows("none.log"), rows("ws.log"), rows("wss.log")
kept = [int(x) for x in re.findall(r"free=(\d+)K", open("after.log").read())]
first = int(re.search(r"free=(\d+)K", open("none.log").read())[1])
checks = {"without connections nothing is kept": len(none) == 5 and all(a <= 0 for _, a in none),
          "WS connection within 16 KB for both ends": len(ws) == 8 and sorted(p for p, _ in ws)[4] <= 16384,
          "WSS connection within 110 KB for both ends": len(wss) == 8 and sorted(p for p, _ in wss)[4] <= 112640,
          "at most 400 KB not back after 75 s": first - kept[-1] <= 400}
print(checks, "not back:", first - kept[-1], "KB")
raise SystemExit(not all(checks.values()))
P
}
job "mbedTLS profiles apart (check-tls-link.sh)" link.log "$here/check-tls-link.sh" &
job "WS and WSS with an independent peer (run-net.sh)" net.log "$here/run-net.sh" "$name-net" &
job "served files stay in their mount (run-serve.sh)" serve.log "$here/run-serve.sh" "$name-serve" &
job "memory" memory.log memory &
(for m in 32 64 256 1024; do job "descriptor default, $m MB" fd$m.log descriptors $m; done) &
wait
