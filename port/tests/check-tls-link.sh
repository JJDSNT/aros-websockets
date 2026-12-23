#!/bin/sh
# check-tls-link.sh [SDK_DIR] - the mbedTLS a consumer of the lws SDK really
# gets: headers, profile and archives must be one set, chosen by name and not
# by library search order. Host-side only (compile and link); takes seconds.
set -eu
here=$(CDPATH= cd -P -- "$(dirname -- "$0")" && pwd)
sdk=$(realpath -e "${1:-$here/../../.work/sdk-x86_64}")
pair=$(realpath -e "$HOME/aros-sdk/hosted-x86_64/current")
cc="$pair/bin/x86_64-aros-gcc"
dev="$pair/guest/Developer/lib"
t=$(mktemp -d); trap 'rm -rf "$t"' EXIT
bad=0
ok() { echo "PASS $1"; }
no() { echo "FAIL $1"; bad=1; }
inc="-I$sdk/include -I$sdk/include/mbedtls-lws"
ours="-lmbedtls-lws -lmbedx509-lws -lmbedcrypto-lws"
stock="-lmbedtls -lmbedx509 -lmbedcrypto"
link() { "$cc" $inc "$here/lws-peer.c" "$t"/extra*.o -L"$sdk/lib" -lwebsockets -lnet "$@" -lpthread -o "$t/out" -Wl,-Map="$t/map" > "$t/log" 2>&1; }
echo 'int extra;' > "$t/extra0.c"; "$cc" -c "$t/extra0.c" -o "$t/extra0.o"

# 1. link map: the three archives of the profile, and no other mbedTLS
if link $ours; then
	grep -oE '/[^ ()]*libmbed[^ ()]*\.a' "$t/map" | xargs -n1 realpath | sort -u > "$t/used"
	sed 's/^/     /' "$t/used"
	for l in mbedtls mbedx509 mbedcrypto; do echo "$sdk/lib/lib$l-lws.a"; done | sort > "$t/want"
	cmp -s "$t/used" "$t/want" && ok "link map: only the profile's three archives" || no "link map"
else no "consumer link"; tail -5 "$t/log"; fi

# 2. headers: the profile's sizes hold under libwebsockets.h, and another
#    configuration is refused at compile time
printf '#include <libwebsockets.h>\n#include <mbedtls_profile.h>\nMBEDTLS_PROFILE_REQUIRE;\n' > "$t/h.c"
"$cc" $inc -c "$t/h.c" -o "$t/h.o" > "$t/log" 2>&1 && ok "headers match the archives' layout" || { no "headers"; head -5 "$t/log"; }
"$cc" $inc '-DMBEDTLS_CONFIG_FILE="mbedtls_aros_config.h"' -c "$t/h.c" -o "$t/h2.o" > "$t/log" 2>&1 && no "AROS base profile accepted" ||
	{ grep -q 'not the profile of the archives' "$t/log" && ok "another profile's headers refused at compile time" || no "refused for another reason"; }

# 3. archives: the SDK's own, or one of the three swapped, are refused
refused() { link $2 && no "$1 accepted" || { grep -q "_profile_lws_" "$t/log" && ok "$1 refused at link time" || { no "$1: failed for another reason"; tail -3 "$t/log"; }; }; }
refused "SDK's own mbedTLS" "$stock"
refused "SDK's mbedcrypto with the profile's others" "-lmbedtls-lws -lmbedx509-lws -lmbedcrypto"
refused "SDK's mbedx509 with the profile's others" "-lmbedtls-lws -lmbedx509 -lmbedcrypto-lws"

# 4. a second marked profile in the same program is a duplicate definition
echo 'const char *const mbedtls_profile = "other";' > "$t/extra1.c"; "$cc" -c "$t/extra1.c" -o "$t/extra1.o"
link $ours && no "two profiles accepted" || { grep -q 'multiple definition.*mbedtls_profile' "$t/log" && ok "two marked profiles refused at link time" || { no "two profiles: other reason"; tail -3 "$t/log"; }; }
rm "$t/extra1.o"

# 5. the SDK itself is untouched and still serves its own consumers
[ -f "$dev/libmbedtls.a" ] && "$cc" '-xc' - -o "$t/stock" $stock -lnet <<'C' > "$t/log" 2>&1 && ok "a consumer of the SDK's own mbedTLS still links" || { no "SDK consumer"; tail -3 "$t/log"; }
#include <mbedtls/version.h>
#include <mbedtls/sha256.h>
int main(void) { unsigned char o[32]; return mbedtls_sha256(o, 0, o, 0); }
C
exit $bad
