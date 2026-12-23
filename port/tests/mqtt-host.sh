#!/bin/sh
# mqtt-host.sh ROOT DIR - broker and independent observer for run-mqtt.sh.
# DIR (inside ROOT as /tmp/NAME) has the configuration; logs go there.
set -u
here=$(CDPATH= cd -P -- "$(dirname -- "$0")" && pwd)
root=$1; name=$2; d="$root/tmp/$name"
mount --rbind /dev "$root/dev"; mount --rbind /proc "$root/proc"
ch() { chroot "$root" "$@"; }
ch /usr/sbin/mosquitto -v -c "/tmp/$name/conf" > "$d/broker.log" 2>&1 &
python3 -I "$here/wait-port.py" 127.0.0.1 1883 20
# everything AROS publishes, seen by mosquitto_sub: topic, QoS, length, payload
ch /usr/bin/mosquitto_sub -h 127.0.0.1 -u host -P hostpw -q 2 -t 'aros/#' -F '%t %q %l %x' > "$d/seen.log" 2>&1 &
# each time the AROS client subscribes, send it 20 messages for each QoS
seen=0
while :; do
	n=$(grep -c 'host/# (QoS 2)' "$d/broker.log")
	if [ "$n" -gt "$seen" ]; then
		seen=$((seen + 1))
		for q in 0 1 2; do
			seq 20 | ch /usr/bin/mosquitto_pub -h 127.0.0.1 -u host -P hostpw -q $q -t host/$q -l &
		done
	fi
	sleep 0.2
done
