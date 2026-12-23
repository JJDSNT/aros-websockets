#!/bin/sh
# run-http-client.sh RUN_NAME - the lws HTTP client on AROS (lws-get.c) against
# nginx (.work/peers/nginx, unpacked from Ubuntu's package): http, https and
# h2, bodies both ways, redirects, refused certificates, and a server that
# misbehaves (bad-http.py). Checks what the client got and what nginx saw.
set -eu
here=$(CDPATH= cd -P -- "$(dirname -- "$0")" && pwd)
repo=$(dirname "$(dirname "$here")")
name=${1:?run name}
w="$repo/.work"; sdk="${LWS_SDK_DIR:-$w/sdk-x86_64}"; pair=$(realpath -e "$HOME/aros-sdk/hosted-x86_64/current")
t=$(mktemp -d); trap 'rm -rf "$t"' EXIT
"$pair/bin/x86_64-aros-gcc" -O2 -Wall -I"$sdk/include" -I"$sdk/include/mbedtls-lws" "$here/lws-get.c" -o "$t/lws-get" \
	-L"$sdk/lib" -lwebsockets -lnet -lmbedtls-lws -lmbedx509-lws -lmbedcrypto-lws -lz.static -lpthread
mkdir -p "$t/www/put" "$t/certs" "$t/tmp"
"$here/make-certs.sh" "$t/certs" >/dev/null 2>&1
echo '<html>nginx</html>' > "$t/www/index.html"
head -c 3000000 /dev/urandom > "$t/www/big.bin"
{ echo '<!--#echo var="request_method" -->'; head -c 200000 /dev/urandom | base64; } > "$t/www/chunked.shtml"
: > "$t/www/empty"
{ cat "$pair/guest/System/Network/AROSTCP/db/hosts"; echo '192.168.166.1 peer.test'; } > "$t/hosts"
cat > "$t/conf" <<C
daemon off; pid $t/pid; error_log $t/error.log; worker_processes 1;
events { worker_connections 200; }
http {
	log_format f '\$server_port \$server_protocol \$request_method \$uri \$status \$connection \$ssl_protocol';
	access_log $t/access.log f;
	client_body_temp_path $t/tmp/b; proxy_temp_path $t/tmp/p; fastcgi_temp_path $t/tmp/f;
	uwsgi_temp_path $t/tmp/u; scgi_temp_path $t/tmp/s;
	types { text/html html shtml; application/octet-stream bin; }
	server {
		listen 9701; listen 9702 ssl http2; server_name peer.test;
		ssl_certificate $t/certs/server.pem; ssl_certificate_key $t/certs/server.key;
		root $t/www; client_max_body_size 10m;
		location ~ shtml { ssi on; }
		location /put/ { dav_methods PUT; }
		location = /slow { alias $t/www/big.bin; limit_rate 1m; }
		location = /relative { return 302 /index.html; }
		location = /tohttps { return 301 https://peer.test:9702/index.html; }
		location = /tohttp { return 301 http://peer.test:9701/index.html; }
		location = /loop { return 302 /loop; }
	}
}
C
a="C:lws-get peer.test peer.test"; ca="ca=SYS:certs/ca.pem"; b="C:lws-get peer.test 192.168.166.1 9703"
set --
g() { n=$1; shift; echo "$* >SYS:out/$n.log *>SYS:out/$n.err"; }
{
	g warmup $a 9701 /index.html timeout=15
	for k in "p 9701" "s 9702 $ca h1" "h 9702 $ca"; do
		set -- $k; k=$1; port=$2; shift 2
		g $k-index $a $port /index.html "$@"
		g $k-big $a $port /big.bin "$@"
		g $k-chunked $a $port /chunked.shtml "$@"
		g $k-empty $a $port /empty "$@"
		g $k-404 $a $port /none "$@"
		g $k-many $a $port /big.bin "$@" n=10
		g $k-put $a $port /put/$k "$@" put=1000000
		g $k-slow $a $port /slow "$@"
		g $k-relative $a $port /relative "$@"
		g $k-stay $a $port /relative "$@" stay
		g $k-loop $a $port /loop "$@" timeout=5
	done
	g tohttps $a 9701 /tohttps $ca-unused
	g tohttp $a 9702 /tohttp $ca
	g tohttp-h1 $a 9702 /tohttp $ca h1
	g wrongca $a 9702 /index.html ca=SYS:certs/other.pem
	g wrongname C:lws-get wrong.test peer.test 9702 /index.html $ca
	g refused $a 9799 /index.html
	for k in short never stall garbage bigheader close; do g bad-$k $b /$k timeout=5; done
} | sed 's/ ca=SYS:certs\/ca.pem-unused//' > "$t/cmds"
set --
while read -r l; do set -- "$@" "$l"; done < "$t/cmds"
rc=0
RUN_NET=1 RUN_FILES="$t/certs/ca.pem:certs/ca.pem $t/certs/other.pem:certs/other.pem $t/hosts:System/Network/AROSTCP/db/hosts" \
RUN_HOST="python3 -I $here/bad-http.py 9703 & exec $w/peers/nginx/usr/sbin/nginx -c $t/conf" \
"$repo/port/run-aros.sh" "$name" 110 "$t/lws-get" -- "$@" >/dev/null 2>&1 || rc=$?
o="$w/runs/$name/upper/out"; cp "$t/access.log" "$t/error.log" "$o/" 2>/dev/null || true
python3 -I "$here/check-http-client.py" "$o" "$t/www" || rc=1
exit $rc
