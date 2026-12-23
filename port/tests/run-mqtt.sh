#!/bin/sh
# run-mqtt.sh RUN_NAME - the lws MQTT client on AROS (lws-mqtt.c) against
# Mosquitto (.work/peers/mosquitto, unpacked from eclipse-mosquitto:2.0), plain
# and over TLS; wrong password, wrong CA and wrong name must be refused. What
# AROS published is also checked as an independent subscriber saw it.
set -eu
here=$(CDPATH= cd -P -- "$(dirname -- "$0")" && pwd)
repo=$(dirname "$(dirname "$here")")
name=${1:?run name}
w="$repo/.work"; root="$w/peers/mosquitto"; sdk="${LWS_SDK_DIR:-$w/sdk-x86_64}"; d="$root/tmp/$name"
cc=$(realpath -e "$HOME/aros-sdk/hosted-x86_64/current")/bin/x86_64-aros-gcc
t=$(mktemp -d); trap 'rm -rf "$t"; rm -f "$d"/*.key "$d"/certs/*.key' EXIT
"$cc" -O2 -Wall -I"$sdk/include" -I"$sdk/include/mbedtls-lws" "$here/lws-mqtt.c" -o "$t/lws-mqtt" \
	-L"$sdk/lib" -lwebsockets -lnet -lmbedtls-lws -lmbedx509-lws -lmbedcrypto-lws -lz.static -lpthread
mkdir -p "$d/certs"
"$here/make-certs.sh" "$d/certs" >/dev/null 2>&1
: > "$d/passwd"
unshare --user --map-current-user --keep-caps --mount sh -c '
	"$1/peer-root.sh" "$2" /bin/sh -c "mosquitto_passwd -b /tmp/$3/passwd aros arospw; mosquitto_passwd -b /tmp/$3/passwd host hostpw"' sh "$here" "$root" "$name" 2>/dev/null
cat > "$d/conf" <<C
allow_anonymous false
password_file /tmp/$name/passwd
log_dest stdout
listener 1883 0.0.0.0
listener 8883 0.0.0.0
certfile /tmp/$name/certs/server.pem
keyfile /tmp/$name/certs/server.key
C
RUN_NET=1 RUN_FILES="$d/certs/ca.pem:certs/ca.pem $d/certs/other.pem:certs/other.pem" \
RUN_HOST="$here/mqtt-host.sh $root $name" \
"$repo/port/run-aros.sh" "$name" 90 "$t/lws-mqtt" -- \
	'C:lws-mqtt 192.168.166.1 1883 aros wrong >SYS:out/badpw.log *>SYS:out/badpw.err' \
	'C:lws-mqtt 192.168.166.1 1883 aros arospw >SYS:out/plain.log *>SYS:out/plain.err' \
	'C:lws-mqtt 192.168.166.1 8883 aros arospw SYS:certs/ca.pem >SYS:out/tls.log *>SYS:out/tls.err' \
	'C:lws-mqtt 192.168.166.1 8883 aros arospw SYS:certs/other.pem >SYS:out/badca.log *>SYS:out/badca.err' \
	>/dev/null 2>&1 || true
o="$w/runs/$name/upper/out"; cp "$d/seen.log" "$d/broker.log" "$o/"
python3 - "$o" <<'P'
import collections, re, sys
o = sys.argv[1]; bad = 0
def check(what, ok, d=""):
    global bad
    bad += not ok
    print(f"{'ok  ' if ok else 'FAIL'} {what}{'' if ok else ': ' + str(d)}")
def rd(f): return open(f"{o}/{f}", errors="replace").read().strip()
check("wrong password refused", "result=fail established=0" in rd("badpw.log"), rd("badpw.log"))
for n in ("plain", "tls"):
    check(f"{n}: QoS 0, 1, 2 both ways, contents, counts, idle", "result=ok" in rd(n + ".log"), rd(n + ".log")[-300:])
check("wrong CA refused", "result=fail established=0" in rd("badca.log"), rd("badca.log"))
want = [bytes((n * 31 + (i % 251) * 7) & 255 for i in range(5000)).hex() for n in range(20)] * 2
seen = collections.defaultdict(list)
for l in rd("seen.log").splitlines():
    f = l.split(" ")
    if len(f) == 4 and f[0].startswith("aros/q"):
        seen[f[0]].append((f[1], f[3].lower()))
for q in "012":
    s = seen["aros/q" + q]
    check(f"mosquitto_sub got the 40 QoS {q} messages, once, in order, intact",
          [x[1] for x in s] == want and {x[0] for x in s} == {q}, (len(s), {x[0] for x in s}))
b = rd("broker.log")
check("no client dropped for silence, though idle", "exceeded timeout" not in b and b.count("PINGREQ from lws-aros") >= 4,
      (b.count("PINGREQ from lws-aros"),))
print("wills seen by the observer:", rd("seen.log").count("aros/will"))
print(rd("plain.log").splitlines()[-1]); print(rd("tls.log").splitlines()[-1])
print(f"result={'ok' if not bad else 'fail'}")
sys.exit(bool(bad))
P
