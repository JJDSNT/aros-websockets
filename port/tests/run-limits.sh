#!/bin/sh
# run-limits.sh RUN_NAME http|https|client|load|loads|slow|slows - lws on AROS with peers that are
# slow, stall or leave, and memory after load (lws-limits.c, check-limits.py).
set -eu
here=$(CDPATH= cd -P -- "$(dirname -- "$0")" && pwd)
repo=$(dirname "$(dirname "$here")")
name=${1:?run name}; what=${2:?http, https, client, load, slow, or loads and slows (over TLS)}
w="$repo/.work"; sdk="${LWS_SDK_DIR:-$w/sdk-x86_64}"
cc=$(realpath -e "$HOME/aros-sdk/hosted-x86_64/current")/bin/x86_64-aros-gcc
t=$(mktemp -d); trap 'rm -rf "$t"; rm -f "$w/runs/$name/inputs/certs/server.key"' EXIT
"$cc" -O2 -Wall -I"$sdk/include" -I"$sdk/include/mbedtls-lws" "$here/lws-limits.c" -o "$t/lws-limits" \
	-L"$sdk/lib" -lwebsockets -lnet -lmbedtls-lws -lmbedx509-lws -lmbedcrypto-lws -lz.static -lpthread
"$cc" -O2 "$here/tcp-mem.c" -o "$t/tcp-mem" -lnet
mkdir "$t/www" "$t/certs"
"$here/make-certs.sh" "$t/certs" >/dev/null 2>&1
echo '<html>AROS</html>' > "$t/www/index.html"
head -c 3000000 /dev/urandom > "$t/www/big.bin"
head -c 500000 "$t/www/big.bin" > "$t/www/part.bin"
limit=5
c="python3 -I $here/check-limits.py"
case $what in
http) host="$c server 192.168.166.2 9801"; cmd='server 9801 SYS:www' ;;
https) host="$c server 192.168.166.2 9802 $t/certs/ca.pem"; cmd='server 9802 SYS:www SYS:certs/server.pem SYS:certs/server.key' ;;
load) limit=60; host="$c load 192.168.166.2 9804"; cmd='server 9804 SYS:www' ;;
loads) limit=60; host="$c load 192.168.166.2 9805 $t/certs/ca.pem"; cmd='server 9805 SYS:www SYS:certs/server.pem SYS:certs/server.key' ;;
slow) limit=60; host="python3 -I $here/wait-port.py 192.168.166.2 9806; python3 -I $here/slow-many.py 192.168.166.2 9806 /part.bin $t/www/part.bin - 40 80 110; curl -s --noproxy '*' -m 5 http://192.168.166.2:9806/quit"; cmd='server 9806 SYS:www' ;;
slows) limit=60; host="python3 -I $here/wait-port.py 192.168.166.2 9807; python3 -I $here/slow-many.py 192.168.166.2 9807 /part.bin $t/www/part.bin $t/certs/ca.pem 40 80 110; curl -sk --noproxy '*' -m 5 https://192.168.166.2:9807/quit"; cmd='server 9807 SYS:www SYS:certs/server.pem SYS:certs/server.key' ;;
client) host="$c client 9803"; cmd='client 192.168.166.1 9803' ;;
*) exit 2 ;;
esac
RUN_NET=1 RUN_FILES="$t/www:www $t/certs/server.pem:certs/server.pem $t/certs/server.key:certs/server.key" RUN_HOST="$host" \
"$repo/port/run-aros.sh" "$name" 420 "$t/lws-limits" "$t/tcp-mem" -- "SetEnv LWS_LIMIT $limit" \
	"C:tcp-mem 0 0 0 >SYS:out/mem-before.log" "C:lws-limits $cmd >SYS:out/lws.log *>SYS:out/lws.err" \
	"C:tcp-mem 0 0 0 >SYS:out/mem-after.log" >/dev/null 2>&1 || true
cat "$w/runs/$name/host.log" "$w/runs/$name/upper/out/lws.log"
echo "system memory before and after the program:" $(cat "$w/runs/$name"/upper/out/mem-before.log "$w/runs/$name"/upper/out/mem-after.log | grep -o "free=.*")
grep -q '^result=ok' "$w/runs/$name/upper/out/lws.log"
[ "$what" = client ] || grep -q '^result=ok' "$w/runs/$name/host.log"
