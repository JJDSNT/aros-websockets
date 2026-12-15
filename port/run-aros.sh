#!/bin/sh
# Boot AROS hosted x86_64 on a composed guest and run commands in it.
#
# The guest is an overlay (POLICY section 6): the pair's reference image and
# an inputs layer (programs, startup script) are read-only lower layers; the
# run writes only to its own upper layer. Never copy the reference image.
# Runs in a private user and mount namespace, so the mount goes away with
# the run however it ends.
#
# usage: port/run-aros.sh RUN_NAME TIMEOUT_S PROGRAM... -- AROS_COMMAND...
#   PROGRAM       host files copied into the inputs layer as C:<name>
#   AROS_COMMAND  lines run by the guest's startup script, after AROSTCP
# The run keeps .work/runs/RUN_NAME/{upper,serial.log,manifest.txt}; the
# guest's SYS:out/ is in upper/out.
set -eu
here=$(CDPATH= cd -P -- "$(dirname -- "$0")" && pwd)
work="$(dirname "$here")/.work"
name=$1; timeout_s=$2; shift 2
pair=$(realpath -e "$HOME/aros-sdk/hosted-x86_64/current")
image="$pair/guest"
run="$work/runs/$name"
[ ! -e "$run" ] || { echo "$run exists" >&2; exit 2; }

"$HOME/aros-sdk/tools/disk-check.sh" "$work"
mkdir -p "$run/inputs/C" "$run/inputs/S" "$run/inputs/out" \
	"$run/upper" "$run/ovl-work" "$run/merged"
while [ $# -gt 0 ] && [ "$1" != -- ]; do
	cp "$1" "$run/inputs/C/"
	shift
done
[ $# -gt 0 ] && shift
{
	echo 'FailAt 21'
	echo 'Stack 262144'
	echo 'Execute SYS:System/Network/AROSTCP/S/startnet'
	for c in "$@"; do echo "$c"; done
	echo 'Echo done >SYS:out/done.log'
	echo 'Shutdown'
} > "$run/inputs/S/run"
printf 'Run >NIL: Execute S:run\n' > "$run/inputs/S/User-Startup"
{
	echo "pair=$pair"
	echo "image=$image"
	echo "inputs=$run/inputs"
	( cd "$run/inputs" && find . -type f -exec sha256sum {} + | sort -k2 )
} > "$run/manifest.txt"

unshare --user --map-current-user --keep-caps --mount sh -eu -c '
	run=$1; image=$2; t=$3
	mount -t overlay overlay \
		-o "lowerdir=$run/inputs:$image,upperdir=$run/upper,workdir=$run/ovl-work" \
		"$run/merged"
	cd "$run/merged"
	rc=0
	timeout "$t" xvfb-run -a boot/linux/AROSBootstrap \
		> "$run/serial.log" 2>&1 || rc=$?
	cd /
	umount "$run/merged" 2>/dev/null || umount -l "$run/merged"
	echo "bootstrap_rc=$rc" >> "$run/manifest.txt"
' sh "$run" "$image" "$timeout_s"
rm -rf "$run/ovl-work" "$run/merged"
if [ -f "$run/upper/out/done.log" ]; then
	echo "run complete: $run/upper/out"
else
	echo "run did not complete; see $run/serial.log" >&2
	exit 1
fi
