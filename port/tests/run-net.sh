#!/bin/sh
# run-net.sh RUN_NAME - interoperability and TLS checks of the AROS build
# against the independent Python peer (port/tests/peer.py, websockets wheel
# unpacked in .work/peer-lib), over a private tap (port/run-aros.sh RUN_NET=1).
#
# Checks: warm-up (absorbs AROSTCP interface bring-up, AROS-NET-7); ws client
# resolving a name through AROSTCP; wss client verifying a test CA from a
# file; wss with a wrong name and with a wrong CA (both must be refused);
# lws server against the Python client, plain and as a wss server over TLS 1.3
# and TLS 1.2 (chain and name verified by the client). Exit 0 only if every check holds.
set -eu
here=$(CDPATH= cd -P -- "$(dirname -- "$0")" && pwd)
repo=$(dirname "$(dirname "$here")")
work="$repo/.work"
name=${1:?run name}
bin="${LWS_BUILD_DIR:-$work/build-x86_64}/examples/lws-peer"
lib="$work/peer-lib"
[ -d "$lib/websockets" ] || { echo "unpack the websockets wheel into $lib" >&2; exit 2; }
certs="$work/runs/$name.certs"
mkdir -p "$certs"
"$here/make-certs.sh" "$certs"
image=$(realpath -e "$HOME/aros-sdk/hosted-x86_64/current")/guest
{ cat "$image/System/Network/AROSTCP/db/hosts"; echo '192.168.166.1 peer.test'; } > "$certs/hosts"

P="python3 -I $here/peer.py --lib $lib"
tls="--tls $certs/server.pem $certs/server.key"
RUN_NET=1 \
RUN_FILES="$certs/ca.pem:certs/ca.pem $certs/other.pem:certs/other.pem $certs/server.pem:certs/server.pem $certs/server.key:certs/server.key $certs/hosts:System/Network/AROSTCP/db/hosts" \
RUN_HOST="$P server 9400 --timeout 150 & $P server 9401 --timeout 150 & $P server 9402 $tls --timeout 150 & $P server 9403 $tls --timeout 40 & $P server 9405 $tls --timeout 40 & $P client ws://192.168.166.2:9404/ 200 4096 --retry 150; $P client wss://192.168.166.2:9406/ 200 4096 --retry 60 --ca $certs/ca.pem --name peer.test --tls-version 1.3; $P client wss://192.168.166.2:9407/ 200 4096 --retry 60 --ca $certs/ca.pem --name peer.test --tls-version 1.2; wait" \
"$repo/port/run-aros.sh" "$name" 300 "$bin" -- \
	'C:lws-peer client peer.test 192.168.166.1 9400 1 16 >SYS:out/0-warmup.log' \
	'C:lws-peer client peer.test peer.test 9401 200 4096 >SYS:out/1-ws-name.log' \
	'C:lws-peer client peer.test peer.test 9402 200 4096 SYS:certs/ca.pem >SYS:out/2-wss.log' \
	'C:lws-peer client wrong.test 192.168.166.1 9403 5 64 SYS:certs/ca.pem >SYS:out/3-wss-wrongname.log' \
	'C:lws-peer client peer.test 192.168.166.1 9405 5 64 SYS:certs/other.pem >SYS:out/5-wss-wrongca.log' \
	'C:lws-peer server 9404 200 >SYS:out/4-server.log' \
	'C:lws-peer server 9406 200 SYS:certs/server.pem SYS:certs/server.key >SYS:out/6-wss-server13.log' \
	'C:lws-peer server 9407 200 SYS:certs/server.pem SYS:certs/server.key >SYS:out/7-wss-server12.log'
rm -f "$certs"/*.key "$work/runs/$name/inputs/certs/server.key"   # throwaway keys do not outlive the run

out="$work/runs/$name/upper/out"
ok=1
check() { grep -q "$2" "$out/$1" || { echo "FAIL $1: expected $2"; ok=0; }; }
check 0-warmup.log 'result=ok'
check 1-ws-name.log 'result=ok .*matched=200'
check 2-wss.log 'result=ok role=client tls=1 .*matched=200'
check 3-wss-wrongname.log 'does not match with the expected CN'
check 5-wss-wrongca.log 'not correctly signed by the trusted CA'
check 4-server.log 'result=ok role=server .*echoed=200'
check 6-wss-server13.log 'result=ok role=server .*echoed=200'
check 7-wss-server12.log 'result=ok role=server .*echoed=200'
for v in 0 TLSv1.3 TLSv1.2; do
	grep -q "result=ok role=client matched=200 .*tls=$v " "$work/runs/$name/host.log" || { echo "FAIL host client tls=$v"; ok=0; }
done
[ $ok = 1 ] && echo "run-net: all checks passed ($out)"
[ $ok = 1 ]
