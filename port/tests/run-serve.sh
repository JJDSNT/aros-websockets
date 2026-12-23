#!/bin/sh
# run-serve.sh RUN_NAME [SDK_DIR] - serve files from AROS and ask for paths
# that AmigaDOS reads differently from Unix (port/tests/check-serve.py), with
# an absolute, a relative and a "." origin, linked with and without -nix.
set -eu
here=$(CDPATH= cd -P -- "$(dirname -- "$0")" && pwd)
repo=$(dirname "$(dirname "$here")")
name=${1:?run name}
sdk=$(realpath -e "${2:-$repo/.work/sdk-x86_64}")
cc=$(realpath -e "$HOME/aros-sdk/hosted-x86_64/current")/bin/x86_64-aros-gcc
t=$(mktemp -d); trap 'rm -rf "$t"' EXIT
for v in ados nix; do
	flag=; [ $v = nix ] && flag=-nix
	"$cc" -O2 -Wall $flag -I"$sdk/include" -I"$sdk/include/mbedtls-lws" "$here/lws-serve.c" -o "$t/serve-$v" \
		-L"$sdk/lib" -lwebsockets -lnet -lmbedtls-lws -lmbedx509-lws -lmbedcrypto-lws -lz.static -lpthread
done
mkdir -p "$t/www/sub" "$t/www/private"
echo PUBLIC | tee "$t/www/index.html" > "$t/www/sub/index.html"
echo SECRET | tee "$t/www/private/index.html" > "$t/secret.txt"
echo user:password > "$t/logins"
RUN_NET=1 RUN_FILES="$t/www:www $t/secret.txt:secret.txt $t/logins:logins" \
RUN_HOST="python3 -I $here/check-serve.py 192.168.166.2 9501 9502 9503 9504 9505" \
"$repo/port/run-aros.sh" "$name" 200 "$t/serve-ados" "$t/serve-nix" -- \
	'C:serve-ados 9501 SYS:www >SYS:out/1.log *>SYS:out/1.err' \
	'CD SYS:' \
	'C:serve-ados 9502 www >SYS:out/2.log *>SYS:out/2.err' \
	'C:serve-nix 9503 SYS:www >SYS:out/3.log *>SYS:out/3.err' \
	'C:serve-nix 9504 www >SYS:out/4.log *>SYS:out/4.err' \
	'CD SYS:www' \
	'C:serve-nix 9505 . >SYS:out/5.log *>SYS:out/5.err'
cat "$repo/.work/runs/$name/host.log"
tail -1 "$repo/.work/runs/$name/host.log" | grep -q 'result=ok'
