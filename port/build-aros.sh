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

build="$work/build-$target"
compat="$here/aros"
cflags="-include $compat/include/lws_aros_config.h -I$compat/include \
-D__CONFIG_ROADSHOW__ -D_GNU_SOURCE=1 -D__BSD_VISIBLE=1"

cmake -S "$src" -B "$build" -G Ninja \
	-DCMAKE_TOOLCHAIN_FILE="$here/cmake/aros-$target.cmake" \
	-DCMAKE_BUILD_TYPE=Release \
	-DCMAKE_C_FLAGS="$cflags" \
	-DLWS_WITH_SHARED=OFF -DLWS_WITH_STATIC=ON \
	-DLWS_WITHOUT_TESTAPPS=ON -DLWS_WITH_MINIMAL_EXAMPLES=OFF \
	-DLWS_WITH_SSL=ON -DLWS_WITH_MBEDTLS=ON \
	-DLWS_WITH_HTTP3=OFF -DLWS_ROLE_QUIC=OFF \
	${LWS_EXTRA_CMAKE:-}
ninja -C "$build" -k 0
