#!/bin/sh
# run-http.sh RUN_NAME [SDK_DIR] - http and https server on AROS against curl
# (port/tests/lws-http.c, check-http.py) over a private tap.
set -eu
here=$(CDPATH= cd -P -- "$(dirname -- "$0")" && pwd)
repo=$(dirname "$(dirname "$here")")
name=${1:?run name}
sdk=$(realpath -e "${2:-$repo/.work/sdk-x86_64}")
cc=$(realpath -e "$HOME/aros-sdk/hosted-x86_64/current")/bin/x86_64-aros-gcc
t=$(mktemp -d); trap 'rm -rf "$t"; rm -f "$repo/.work/runs/$name/inputs/certs/server.key"' EXIT
"$cc" -O2 -Wall -I"$sdk/include" -I"$sdk/include/mbedtls-lws" "$here/lws-http.c" -o "$t/lws-http" \
	-L"$sdk/lib" -lwebsockets -lnet -lmbedtls-lws -lmbedx509-lws -lmbedcrypto-lws -lz.static -lpthread
mkdir "$t/www" "$t/certs"
"$here/make-certs.sh" "$t/certs" >/dev/null 2>&1
echo '<html>AROS</html>' > "$t/www/index.html"
head -c 3000000 /dev/urandom > "$t/www/big.bin"
RUN_NET=1 RUN_FILES="$t/www:www $t/certs/server.pem:certs/server.pem $t/certs/server.key:certs/server.key" \
RUN_HOST="python3 -I $here/check-http.py 192.168.166.2 $t/www $t/certs/ca.pem 9601 9602" \
"$repo/port/run-aros.sh" "$name" 150 "$t/lws-http" -- \
	'Run >NIL: C:lws-http 9601 SYS:www >SYS:out/http.log *>SYS:out/http.err' \
	'C:lws-http 9602 SYS:www SYS:certs/server.pem SYS:certs/server.key >SYS:out/https.log *>SYS:out/https.err' \
	'Wait 2'
cat "$repo/.work/runs/$name/host.log" "$repo/.work/runs/$name"/upper/out/http*.log
tail -1 "$repo/.work/runs/$name/host.log" | grep -q 'result=ok'
