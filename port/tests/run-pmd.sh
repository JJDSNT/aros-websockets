#!/bin/sh
# run-pmd.sh RUN_NAME [SECONDS] - large compressed messages echoed by lws on
# AROS (lws-echo.c, pinging each second) to the independent client
# pmd-stress.py. Finds control frames mixed into a message (port patch 0002).
set -eu
here=$(CDPATH= cd -P -- "$(dirname -- "$0")" && pwd)
repo=$(dirname "$(dirname "$here")")
name=${1:?run name}; s=${2:-40}
w="$repo/.work"; sdk="${LWS_SDK_DIR:-$w/sdk-x86_64}"
cc=$(realpath -e "$HOME/aros-sdk/hosted-x86_64/current")/bin/x86_64-aros-gcc
t=$(mktemp -d); trap 'rm -rf "$t"' EXIT
"$cc" -O2 -Wall -I"$sdk/include" -I"$sdk/include/mbedtls-lws" "$here/lws-echo.c" -o "$t/lws-echo" \
	-L"$sdk/lib" -lwebsockets -lnet -lmbedtls-lws -lmbedx509-lws -lmbedcrypto-lws -lz.static -lpthread
RUN_NET=1 RUN_HOST="python3 -I $here/wait-port.py 192.168.166.2 9001; python3 -I $here/pmd-stress.py --lib $w/peer-lib ws://192.168.166.2:9001/ $s 1 1; curl -s --noproxy '*' -m 5 http://192.168.166.2:9001/quit" \
"$repo/port/run-aros.sh" "$name" $((s + 60)) "$t/lws-echo" -- 'SetEnv LWS_ECHO_PING 1' \
	'C:lws-echo server 9001 >SYS:out/echo.log *>SYS:out/echo.err' >/dev/null 2>&1 || true
cat "$w/runs/$name/host.log"
grep -q '^result=ok' "$w/runs/$name/host.log"
