#!/bin/sh
# run-m68k.sh RUN_NAME - protocol checks on the emulated big-endian Amiga.
# Not a qualification of m68k. First, that lws refuses to run there as it is
# delivered, for want of an entropy source; then, with programs linked with a
# TEST ONLY seed (test-entropy.c), WebSocket echo, wake-ups between tasks
# and WSS, both ends on the one machine.
set -eu
here=$(CDPATH= cd -P -- "$(dirname -- "$0")" && pwd)
repo=$(dirname "$(dirname "$here")")
name=${1:?run name}
w="$repo/.work"; sdk="$w/sdk-m68k"; pair=$(realpath -e "$HOME/aros-sdk/amiga-m68k/current")
t=$(mktemp -d); trap 'rm -rf "$t"' EXIT
mkdir "$t/seeded" "$t/certs"
cc="$pair/bin/m68k-aros-gcc -O2 -I$sdk/include -I$sdk/include/mbedtls-lws"
libs="-L$sdk/lib -lwebsockets -lnet -lmbedtls-lws -lmbedx509-lws -lmbedcrypto-lws -lz.static -lpthread"
$cc "$here/lws-peer.c" -o "$t/peer-as-delivered" $libs
for p in lws-peer lws-loopback lws-cancel; do
	$cc "$here/$p.c" "$here/test-entropy.c" -o "$t/seeded/$p" $libs
done
head -c 262144 /dev/urandom > "$t/test-seed"
"$here/make-certs.sh" "$t/certs" >/dev/null 2>&1
cat > "$t/script" <<'S'
Execute SYS:System/Network/AROSTCP/S/startnet
C:peer-as-delivered client peer.test 127.0.0.1 9 1 16 >SYS:out/refuse.log *>SYS:out/refuse.err
C:lws-loopback 9401 10 1000 >SYS:out/small.log *>SYS:out/small.err
C:lws-loopback 9402 5 65000 >SYS:out/large.log *>SYS:out/large.err
C:lws-cancel 20 >SYS:out/cancel.log *>SYS:out/cancel.err
SetEnv LWS_PEER_TIMEOUT 150
Run >NIL: C:lws-peer server 9406 2 C:server.pem C:server.key >SYS:out/wss-server.log *>SYS:out/wss-server.err
Wait 5
C:lws-peer client peer.test 127.0.0.1 9406 2 1024 C:ca.pem >SYS:out/wss-client.log *>SYS:out/wss-client.err
Wait 2
S
set -- ; for f in "$t/peer-as-delivered" "$t"/seeded/* "$t/test-seed" "$t/certs/server.pem" "$t/certs/server.key" "$t/certs/ca.pem"; do set -- "$@" --file "$f"; done
python3 -I "$pair/qualification/run-amiga.py.txt" "$pair/guest" "$w/runs/$name" "$t/script" "$@" --timeout 260 --display "${M68K_DISPLAY:-171}" || true
rm -f "$w/runs/$name/inputs/C/server.key" "$w/runs/$name/inputs/C/test-seed"
o="$w/runs/$name/upper/out"; bad=0
check() { if grep -qs "$2" "$o/$1"; then echo "ok   $3"; else echo "FAIL $3"; bad=1; cat "$o/$1" "$o/${1%.log}.err" 2>/dev/null | tail -4; fi; }
check refuse.log 'stage=context' "as delivered: refuses to run without entropy"
check small.log 'result=ok' "seeded: echo of 1000 bytes"
check large.log 'result=ok' "seeded: echo of 65000 bytes"
check cancel.log 'result=ok' "seeded: wake-ups between tasks"
check wss-server.log 'result=ok' "seeded: WSS server"
check wss-client.log 'result=ok' "seeded: WSS client, certificate verified"
grep -h 'result=' "$o"/*.log || true
exit $bad
