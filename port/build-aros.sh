#!/bin/sh
# Reproducible W0/W1 cross-build of upstream libwebsockets for AROS.
# Usage: port/build-aros.sh [target]   (target: x86_64, the hosted-x86_64 pair)
# Sources and build trees live in the ignored .work/ directory.
set -eu
here=$(CDPATH= cd -P -- "$(dirname -- "$0")" && pwd)
repo=$(dirname "$here")
work="$repo/.work"
target=${1:-x86_64}
lws_tag=v5.1.0
lws_rev=5f39aa483715b813f4d85a692fcb361b5d8d0c1b

case "$target" in
x86_64) pairlink="$HOME/aros-sdk/hosted-x86_64/current" ;;
*) echo "unknown target $target" >&2; exit 2 ;;
esac
AROS_PAIR=$(realpath -e "$pairlink"); export AROS_PAIR

src="$work/lws-${lws_tag#v}"
if [ ! -d "$src" ]; then
	git clone -q --depth 1 --branch "$lws_tag" \
		https://github.com/warmcat/libwebsockets.git "$src"
fi
[ "$(git -C "$src" rev-parse HEAD)" = "$lws_rev" ] || {
	echo "$src is not $lws_rev" >&2; exit 1; }
# Port patches (none yet beyond the out-of-tree compat layer)
for p in "$here"/patches/*.patch; do
	[ -e "$p" ] || continue
	git -C "$src" apply --check "$p" 2>/dev/null && git -C "$src" apply "$p"
done

"$HOME/aros-sdk/tools/disk-check.sh" "$work"

build="${LWS_BUILD_DIR:-$work/build-$target}"   # LWS_BUILD_DIR: variant builds
compat="$here/aros"
cflags="-include $compat/include/lws_aros_config.h -I$compat/include \
-D__CONFIG_ROADSHOW__ -D_GNU_SOURCE=1 -D__BSD_VISIBLE=1 \
-Wno-error=conversion -Wno-error=sign-conversion -Wno-error=missing-field-initializers"

cmake -S "$src" -B "$build" -G Ninja \
	-DCMAKE_TOOLCHAIN_FILE="$here/cmake/aros-$target.cmake" \
	-DCMAKE_BUILD_TYPE=Release \
	-DCMAKE_C_FLAGS="$cflags" \
	-DLWS_WITH_SHARED=OFF -DLWS_WITH_STATIC=ON \
	-DLWS_WITHOUT_TESTAPPS=ON -DLWS_WITH_MINIMAL_EXAMPLES=OFF \
	-DLWS_WITH_SSL=ON -DLWS_WITH_MBEDTLS=ON \
	-DLWS_WITH_HTTP3=OFF -DLWS_ROLE_QUIC=OFF \
	-DLWS_WITH_STUB=OFF -DUNIX=ON \
	-DLWS_HAVE_STRERROR=1 -DLWS_WITH_SYS_ASYNC_DNS=OFF \
	${LWS_EXTRA_CMAKE:-}
ninja -C "$build" -k 0

# AROS compat layer: compiled with the same flags and added to the archive
bin="$AROS_PAIR/bin/x86_64-aros"
objs=
for c in "$compat"/src/*.c; do
	o="$build/aros-compat-$(basename "$c" .c).o"
	"$bin-gcc" $cflags -O2 -Wall -Werror -c "$c" -o "$o"
	objs="$objs $o"
done
"$bin-ar" rs "$build/lib/libwebsockets.a" $objs

# Link smoke test: upstream minimal examples against the archive
ex="$src/minimal-examples-lowlevel"
out="$build/examples"
mkdir -p "$out"
link() {
	name=$1; shift
	"$bin-gcc" $cflags -O2 -I"$src/include" -I"$build/include" \
		"$@" -o "$out/$name" \
		-L"$build/lib" -lwebsockets -lnet -lmbedtls -lmbedx509 -lmbedcrypto \
		-lpthread
	echo "linked $out/$name"
}
link lws-ws-server-echo "$ex/ws-server/minimal-ws-server-echo/minimal-ws-server-echo.c"
link lws-ws-client-echo "$ex/ws-client/minimal-ws-client-echo/minimal-ws-client-echo.c"
link lws-http-client "$ex/http-client/minimal-http-client/minimal-http-client.c"
link lws-loopback "$here/tests/lws-loopback.c"
link lws-cancel "$here/tests/lws-cancel.c"
link lws-peer "$here/tests/lws-peer.c"
# descriptor probe: plain bsdsocket, no lws
"$bin-gcc" -O2 -D__CONFIG_ROADSHOW__ "$here/tests/fd-probe.c" -o "$out/fd-probe" -lnet
echo "linked $out/fd-probe"

# Same check built natively on Linux, as a control for the test itself
if [ "${LWS_LINUX_CONTROL:-1}" = 1 ]; then
	lbuild="$work/build-linux"
	cmake -S "$src" -B "$lbuild" -G Ninja -DCMAKE_BUILD_TYPE=Release \
		-DLWS_WITH_SHARED=OFF -DLWS_WITHOUT_TESTAPPS=ON \
		-DLWS_WITH_MINIMAL_EXAMPLES=OFF -DLWS_WITH_SSL=OFF \
		-DLWS_WITH_HTTP3=OFF -DLWS_ROLE_QUIC=OFF -DLWS_WITH_STUB=OFF >/dev/null
	ninja -C "$lbuild" >/dev/null
	cc -O2 -I"$src/include" -I"$lbuild/include" "$here/tests/lws-loopback.c" \
		-o "$lbuild/lws-loopback" -L"$lbuild/lib" -lwebsockets -lpthread
	cc -O2 -I"$src/include" -I"$lbuild/include" "$here/tests/lws-cancel.c" \
		-o "$lbuild/lws-cancel" -L"$lbuild/lib" -lwebsockets -lpthread
	cc -O2 -I"$src/include" -I"$lbuild/include" "$here/tests/lws-peer.c" \
		-o "$lbuild/lws-peer" -L"$lbuild/lib" -lwebsockets -lpthread
	echo "linked $lbuild/lws-loopback"
fi
