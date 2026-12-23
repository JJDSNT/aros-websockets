#!/bin/sh
# peer-root.sh ROOT COMMAND... - run an independent peer from an unpacked
# container file system (.work/peers), inside run-aros.sh's private namespace.
set -eu
root=$1; shift
mount --rbind /dev "$root/dev"
mount --rbind /proc "$root/proc"
exec chroot "$root" "$@"
