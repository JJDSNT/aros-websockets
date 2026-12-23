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

# AROS port layer, compiled with the same flags. Built first so that
# executables linked inside the lws build (upstream minimal
# examples, LWS_WITH_MINIMAL_EXAMPLES=ON) find it; merged into
# libwebsockets.a afterwards.
bin="$AROS_PAIR/bin/x86_64-aros"
mkdir -p "$build/aros-compat"
objs=
for c in "$compat"/src/*.c; do
	o="$build/aros-compat/aros-compat-$(basename "$c" .c).o"
	"$bin-gcc" $cflags -O2 -Wall -Werror -c "$c" -o "$o"
	objs="$objs $o"
done
# The port objects go on every executable's link line as objects, not from an
# archive: otherwise mbedtls_net_init() comes from the SDK's mbedtls_net_aros.o,
# which defines SocketBase, and libnet's autoinit that opens bsdsocket is never
# linked (AROS-MBEDTLS-1): SocketBase stays NULL and the first socket call faults.
# -lnet follows them at once, before the mbedTLS archives lws adds, so that
# SocketBase is libnet's and not mbedtls_net_aros.o's (which would also bring
# a second mbedtls_net_init).
syslibs="-lnet -lmbedtls -lmbedx509 -lmbedcrypto -lpthread"

cmake -S "$src" -B "$build" -G Ninja \
	-DCMAKE_TOOLCHAIN_FILE="$here/cmake/aros-$target.cmake" \
	-DCMAKE_BUILD_TYPE=Release \
	-DCMAKE_C_FLAGS="$cflags" \
	-DCMAKE_C_STANDARD_LIBRARIES="$syslibs" \
	-DCMAKE_EXE_LINKER_FLAGS="$objs -lnet" \
	-DLWS_WITH_SHARED=OFF -DLWS_WITH_STATIC=ON \
	-DLWS_WITHOUT_TESTAPPS=ON -DLWS_WITH_MINIMAL_EXAMPLES=OFF \
	-DLWS_WITH_SSL=ON -DLWS_WITH_MBEDTLS=ON \
	-DLWS_WITH_HTTP3=OFF -DLWS_ROLE_QUIC=OFF \
	-DLWS_WITH_STUB=OFF -DUNIX=ON \
	-DLWS_HAVE_STRERROR=1 -DLWS_WITH_SYS_ASYNC_DNS=OFF \
	${LWS_EXTRA_CMAKE:-}
# The library must build; with LWS_WITH_MINIMAL_EXAMPLES=ON some upstream
# examples need POSIX AROS lacks (fork, socketpair...): counted, not fatal.
ninja -C "$build" websockets
ninja -C "$build" -k 0 >"$build/ninja-all.log" 2>&1 ||
	echo "targets failed: $(grep -c '^FAILED' "$build/ninja-all.log") (see $build/ninja-all.log)"

# The port layer goes into the archive, so consumers link one library
"$bin-ar" rs "$build/lib/libwebsockets.a" $objs

# SDK staging tree: what a consumer needs to build against the static library
# with the plain cross compiler, none of the flags above. Relocatable:
# copy it anywhere, or into an AROS Developer tree.
sdk=${LWS_SDK_DIR:-$work/sdk-$target}
rm -rf "$sdk"
cmake --install "$build" --prefix "$sdk" >/dev/null
# AROS has no <poll.h>; libwebsockets.h includes it (lws-aros-poll.c in the archive)
cp "$compat/include/poll.h" "$sdk/include/poll.h"
# The configuration the SDK mbedTLS archives were built with (AROS-MBEDTLS-2);
# libwebsockets.h selects it on AROS
cp "$compat/include/mbedtls_aros_config.h" "$sdk/include/mbedtls_aros_config.h"
for pc in "$sdk"/lib/pkgconfig/*.pc; do
	sed -i -e 's|^prefix=.*|prefix=${pcfiledir}/../..|' \
	    -e 's|^Libs.private:.*|Libs.private: -lnet -lmbedtls -lmbedx509 -lmbedcrypto -lpthread|' "$pc"
done
mkdir -p "$sdk/share/doc/libwebsockets"
cp "$src/LICENSE" "$sdk/share/doc/libwebsockets/LICENSE"
cp "$repo/port/sdk/README-AROS.md" "$sdk/share/doc/libwebsockets/README-AROS.md"
{
	echo "libwebsockets $lws_tag $lws_rev"
	echo "pair $(basename "$AROS_PAIR")"
	sha256sum "$repo"/port/patches/*.patch | sed "s|$repo/||"
	echo "options ${LWS_EXTRA_CMAKE:-default}"
} > "$sdk/share/doc/libwebsockets/BUILD-INFO.txt"
echo "sdk $sdk"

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
