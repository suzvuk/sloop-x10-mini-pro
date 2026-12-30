#!/bin/sh
# The Android 2.1 emulator as an X10 mini pro (240x320, ARMv5 + VFP, 192 MB). ./emu.sh start | stop
cd "$(dirname "$0")"; cd "${X10_TOOLCHAIN:-toolchain}"; T="$PWD"; IMG="$T/sdk/platforms/android-2.1_r03-linux/images"; E="$T/avd"
case "$1" in
start)
    if [ ! -f "$E/home/avd/x10.avd/config.ini" ]; then
        mkdir -p "$E/home/avd/x10.avd"; cp "$IMG/userdata.img" "$E/home/avd/x10.avd/"
        printf '%s\n' hw.lcd.density=120 hw.lcd.width=240 hw.lcd.height=320 hw.ramSize=192 hw.keyboard=yes hw.keyboard.lid=yes \
            hw.mainKeys=yes hw.cpu.arch=arm hw.cpu.model=arm926 abi.type=armeabi skin.name=240x320 skin.path=240x320 vm.heapSize=16 \
            > "$E/home/avd/x10.avd/config.ini"
        printf 'path=%s\ntarget=android-7\n' "$E/home/avd/x10.avd" > "$E/home/avd/x10.ini"
    fi
    export ANDROID_SDK_ROOT="$T/sdk" ANDROID_HOME="$T/sdk" ANDROID_SDK_HOME="$E/home" ANDROID_AVD_HOME="$E/home/avd"
    L="$T/sdk/tools/lib64"; export DYLD_LIBRARY_PATH="$L:$L/qt/lib"
    cd "$T/sdk/tools"
    trap '' HUP    # (not nohup: macOS drops DYLD_LIBRARY_PATH through its own binaries)
    ./emulator64-arm -avd x10 -sysdir "$IMG" -kernel "$IMG/kernel-qemu" -system "$IMG/system.img" -ramdisk "$IMG/ramdisk.img" \
        -no-window -no-boot-anim -port 5584 $EMU_ARGS < /dev/null > "$E/emu.log" 2>&1 &
    echo $! > "$E/pid" ;;
stop) adb -s emulator-5584 emu kill ;;
esac
