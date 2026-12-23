#!/bin/sh
# Reproducible W0/W1 cross-build of upstream libwebsockets for AROS.
# Usage: port/build-aros.sh [target]   (x86_64: the hosted-x86_64 pair; m68k:
# the amiga-m68k pair)
# Sources and build trees live in the ignored .work/ directory.
set -eu
here=$(CDPATH= cd -P -- "$(dirname -- "$0")" && pwd)
repo=$(dirname "$here")
work="$repo/.work"
target=${1:-x86_64}
# upstream's v5.1-stable branch (fixes after v5.1.0), pinned to one commit
lws_tag=v5.1-stable
lws_rev=9710f89f8afcc63cc133c8cd497481a9d6412939

case "$target" in
x86_64) pairlink="$HOME/aros-sdk/hosted-x86_64/current" ;;
m68k)   pairlink="$HOME/aros-sdk/amiga-m68k/current" ;;
*) echo "unknown target $target" >&2; exit 2 ;;
esac
AROS_PAIR=$(realpath -e "$pairlink"); export AROS_PAIR

src="$work/lws-$(echo "$lws_rev" | cut -c1-10)"
if [ ! -d "$src" ]; then
	git init -q "$src.new"
	git -C "$src.new" fetch -q --depth 1 https://github.com/warmcat/libwebsockets.git "$lws_rev"
	git -C "$src.new" checkout -q --detach FETCH_HEAD
	mv "$src.new" "$src"
fi
[ "$(git -C "$src" rev-parse HEAD)" = "$lws_rev" ] || {
	echo "$src is not $lws_rev" >&2; exit 1; }
# Port patches: each one is in the tree already or must apply
for p in "$here"/patches/*.patch; do
	[ -e "$p" ] || continue
	git -C "$src" apply --check -R "$p" 2>/dev/null || git -C "$src" apply "$p" || {
		echo "$p does not apply to $src" >&2; exit 1; }
done

"$HOME/aros-sdk/tools/disk-check.sh" "$work"

compat="$here/aros"

# mbedTLS: the AROS port's sources with lws' client and server profile. Built
# again only when the pair, the recipe or the profile changes.
tls="$work/mbedtls-$target"
tlskey=$(cat "$here/build-mbedtls.sh" "$compat/mbedtls/lws_mbedtls_config.h" "$AROS_PAIR/pair.json" | sha256sum | cut -d' ' -f1)
if [ "$(cat "$tls/key" 2>/dev/null)" != "$tlskey" ]; then
	"$here/build-mbedtls.sh" "$target" lws "$tls"
	echo "$tlskey" > "$tls/key"
fi

build="${LWS_BUILD_DIR:-$work/build-$target}"   # LWS_BUILD_DIR: variant builds
# lws' configure results depend on the mbedTLS it probed: start over with it
[ "$(cat "$build/tls-key" 2>/dev/null)" = "$tlskey" ] || rm -rf "$build"
mkdir -p "$build"; echo "$tlskey" > "$build/tls-key"

cflags="-I$tls/include/mbedtls-lws -include $compat/include/lws_aros_config.h -I$compat/include \
-D__CONFIG_ROADSHOW__ -D_GNU_SOURCE=1 -D__BSD_VISIBLE=1 \
-Wno-error=conversion -Wno-error=sign-conversion -Wno-error=missing-field-initializers"

# the m68k inline library calls of the AROS headers bind registers this way;
# GCC 6 also reports strict-overflow where it simplified a comparison
[ "$target" = m68k ] && cflags="$cflags -Wno-volatile-register-var -Wno-error=strict-overflow"

# AROS port layer, compiled with the same flags. Built first so that
# executables linked inside the lws build (upstream minimal
# examples, LWS_WITH_MINIMAL_EXAMPLES=ON) find it; merged into
# libwebsockets.a afterwards.
bin="$AROS_PAIR/bin/$target-aros"
mkdir -p "$build/aros-compat"
objs=
for c in "$compat"/src/*.c; do
	o="$build/aros-compat/aros-compat-$(basename "$c" .c).o"
	"$bin-gcc" $cflags -O2 -Wall -Werror -c "$c" -o "$o"
	objs="$objs $o"
done
# The port objects go on every executable's link line, because the lws archive
# gets them only after this build.
syslibs="-lnet -lmbedtls-lws -lmbedx509-lws -lmbedcrypto-lws -lz.static -lpthread"

# permessage-deflate uses the zlib of the AROS SDK. Its header is already in
# the compiler's own path. Naming that directory to lws would put the SDK's
# mbedTLS headers before ours, so lws is given a directory without either.
zlib=$("$bin-gcc" -print-file-name=libz.static.a)
[ -f "$zlib" ] || { echo "no libz.static.a in the pair" >&2; exit 1; }

# LWS_AROS_LDFLAGS=-nix for the upstream tests and examples: AROS' own switch
# for programs that name files the Unix way (./file, /dir/file).
cmake -S "$src" -B "$build" -G Ninja \
	-DCMAKE_TOOLCHAIN_FILE="$here/cmake/aros-$target.cmake" \
	-DCMAKE_BUILD_TYPE=Release \
	-DCMAKE_C_FLAGS="$cflags" \
	-DCMAKE_C_STANDARD_LIBRARIES="$syslibs" \
	-DCMAKE_EXE_LINKER_FLAGS="$objs -L$tls/lib $syslibs ${LWS_AROS_LDFLAGS:-}" \
	-DLWS_WITH_SHARED=OFF -DLWS_WITH_STATIC=ON \
	-DLWS_WITHOUT_TESTAPPS=ON -DLWS_WITH_MINIMAL_EXAMPLES=OFF \
	-DLWS_WITH_SSL=ON -DLWS_WITH_MBEDTLS=ON \
	-DLWS_MBEDTLS_INCLUDE_DIRS="$tls/include/mbedtls-lws" \
	-DLWS_MBEDTLS_LIBRARIES="$tls/lib/libmbedtls-lws.a;$tls/lib/libmbedx509-lws.a;$tls/lib/libmbedcrypto-lws.a" \
	-DLWS_WITH_HTTP3=OFF -DLWS_ROLE_QUIC=OFF \
	-DLWS_WITH_STUB=OFF -DUNIX=ON \
	-DLWS_WITH_RANGES=ON -DLWS_ROLE_MQTT=ON -DLWS_WITHOUT_EXTENSIONS=OFF \
	-DLWS_ZLIB_LIBRARIES="$zlib" -DLWS_ZLIB_INCLUDE_DIRS="$compat/include" \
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
cp "$compat/include/lws_aros.h" "$sdk/include/lws_aros.h"
# mbedTLS as one coherent set: archives, headers and the profile they were
# built with (AROS-MBEDTLS-2), apart from any other mbedTLS in the include
# path; libwebsockets.h selects that profile on AROS
cp -r "$tls/include/." "$sdk/include/"
cp "$tls"/lib/*.a "$sdk/lib/"
for pc in "$sdk"/lib/pkgconfig/*.pc; do
	sed -i -e 's|^prefix=.*|prefix=${pcfiledir}/../..|' \
	    -e 's|^Cflags:.*|Cflags: -I${includedir} -I${includedir}/mbedtls-lws|' \
	    -e 's|^Libs.private:.*|Libs.private: -lnet -lmbedtls-lws -lmbedx509-lws -lmbedcrypto-lws -lz.static -lpthread|' "$pc"
done
mkdir -p "$sdk/share/doc/libwebsockets"
cp "$src/LICENSE" "$sdk/share/doc/libwebsockets/LICENSE"
cp "$tls/LICENSE.mbedtls" "$sdk/share/doc/libwebsockets/"
cp "$repo/port/sdk/README-AROS.md" "$sdk/share/doc/libwebsockets/README-AROS.md"
{
	echo "libwebsockets $lws_tag $lws_rev"
	echo "pair $(basename "$AROS_PAIR")"
	sha256sum "$repo"/port/patches/*.patch | sed "s|$repo/||"
	cat "$tls/BUILD-INFO.txt"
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
		-L"$build/lib" -L"$tls/lib" -lwebsockets -lnet -lmbedtls-lws -lmbedx509-lws -lmbedcrypto-lws \
		-lz.static -lpthread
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
