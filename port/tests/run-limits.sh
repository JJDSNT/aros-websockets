#!/bin/sh
# run-limits.sh RUN_NAME http|https|client|load|loads|slow|slows|local|buffers - lws on AROS with peers that are
# slow, stall or leave, and memory after load (lws-limits.c, check-limits.py).
set -eu
here=$(CDPATH= cd -P -- "$(dirname -- "$0")" && pwd)
repo=$(dirname "$(dirname "$here")")
name=${1:?run name}; what=${2:?http, https, client, load, slow, local, buffers, or loads and slows (over TLS)}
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
buffers) # the default, never smaller, and a policy of the program's own
	limit=60; host="for p in 9811 9812 9813; do $c buffers 192.168.166.2 \$p; done; echo result=ok"
	cmd= ;;
local) host= cmd= ;;
client) host="$c client 9803"; cmd='client 192.168.166.1 9803' ;;
*) exit 2 ;;
esac
if [ "$what" = local ]; then # the slow peers are inside AROS, http then https
	"$cc" -O2 -Wall -D__CONFIG_ROADSHOW__ -I"$sdk/include" -I"$sdk/include/mbedtls-lws" "$here/slow-local.c" -o "$t/slow-local" \
		-L"$sdk/lib" -lwebsockets -lnet -lmbedtls-lws -lmbedx509-lws -lmbedcrypto-lws -lz.static -lpthread
	RUN_FILES="$t/www:www $t/certs/server.pem:certs/server.pem $t/certs/server.key:certs/server.key" \
	"$repo/port/run-aros.sh" "$name" 150 "$t/lws-limits" "$t/slow-local" -- "SetEnv LWS_LIMIT 60" \
		"Run >NIL: C:lws-limits server 9821 SYS:www" "Run >NIL: C:lws-limits server 9822 SYS:www SYS:certs/server.pem SYS:certs/server.key" "Wait 2" \
		"C:slow-local 9821 /part.bin SYS:www/part.bin http 40 80 110 >SYS:out/local.log" \
		"C:slow-local 9822 /part.bin SYS:www/part.bin https 40 80 110 >>SYS:out/local.log" >/dev/null 2>&1 || true
	cat "$w/runs/$name/upper/out/local.log"
	[ "$(grep -c '^result=ok' "$w/runs/$name/upper/out/local.log")" = 2 ]
	exit
fi
if [ "$what" = buffers ]; then
	set -- "SetEnv LWS_LIMIT 60" "C:lws-limits server 9811 SYS:www >SYS:out/b1.log" \
		"SetEnv LWS_SNDBUF 8,0" "C:lws-limits server 9812 SYS:www >SYS:out/b2.log" \
		"SetEnv LWS_SNDBUF 0,32768" "C:lws-limits server 9813 SYS:www >SYS:out/b3.log"
	RUN_NET=1 RUN_FILES="$t/www:www" RUN_HOST="$host" "$repo/port/run-aros.sh" "$name" 100 "$t/lws-limits" -- "$@" >/dev/null 2>&1 || true
	log="$w/runs/$name/host.log"; cat "$log"
	awk '/^sndbuf/ { split($2, a, "="); split($3, b, "="); n++
		if (n == 1) ok += a[2] > 16384 * 2 && b[2] == 16384
		if (n == 2) ok += a[2] > 16384 * 2 && b[2] == a[2]
		if (n == 3) ok += a[2] == 32768 && b[2] == 32768 }
		END { print ok == 3 ? "ok   send buffer: default, off, own policy" : "FAIL send buffer"; exit ok != 3 }' "$log"
	exit
fi
RUN_NET=1 RUN_FILES="$t/www:www $t/certs/server.pem:certs/server.pem $t/certs/server.key:certs/server.key" RUN_HOST="$host" \
"$repo/port/run-aros.sh" "$name" 420 "$t/lws-limits" "$t/tcp-mem" -- "SetEnv LWS_LIMIT $limit" \
	"C:tcp-mem 0 0 0 >SYS:out/mem-before.log" "C:lws-limits $cmd >SYS:out/lws.log *>SYS:out/lws.err" \
	"C:tcp-mem 0 0 0 >SYS:out/mem-after.log" >/dev/null 2>&1 || true
cat "$w/runs/$name/host.log" "$w/runs/$name/upper/out/lws.log"
echo "system memory before and after the program:" $(cat "$w/runs/$name"/upper/out/mem-before.log "$w/runs/$name"/upper/out/mem-after.log | grep -o "free=.*")
case $what in load*) # what the program itself held more at the end than at the start
	awk '/^free at start/ { s = $6; e = $7 } match($0, / free=[0-9]+/) { f[++n] = substr($0, RSTART + 6) + 0 }
		END { g = (f[2] - e) - (f[1] - s); ok = n == 2 && s && g < 500
		print (ok ? "ok  " : "FAIL") " memory: the program holds no more after six loads [" g " KB]"; exit !ok }' \
		"$w/runs/$name/host.log" "$w/runs/$name/upper/out/mem-before.log" "$w/runs/$name/upper/out/mem-after.log" ;;
esac
grep -q '^result=ok' "$w/runs/$name/upper/out/lws.log"
[ "$what" = client ] || grep -q '^result=ok' "$w/runs/$name/host.log"
