#!/bin/sh
# Put the build on the phone, keeping its project (HOME first: that saves it), and start it with the load in the log.
P="${PHONE:-$(adb devices | awk '$2 == "device" && $1 !~ /^emulator/ {print $1; exit}')}"      # or PHONE=its serial number
[ -n "$P" ] || { echo "phone.sh: no phone (USB debugging on?)"; exit 1; }
k() { adb -s $P shell "sendevent /dev/input/event0 1 $1 1; sendevent /dev/input/event0 0 0 0; sendevent /dev/input/event0 1 $1 0; sendevent /dev/input/event0 0 0 0"; }
k 102; sleep 2; adb -s $P install -r "$(dirname "$0")/build/sloop-x10.apk" 2>&1 | tail -1
adb -s $P logcat -c; adb -s $P shell am start -n org.sloop.x10/.SloopActivity --ei stats 1 >/dev/null
