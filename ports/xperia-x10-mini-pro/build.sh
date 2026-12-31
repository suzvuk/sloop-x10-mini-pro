#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-only
# Build SLOOP for the Xperia X10 mini pro.
#   ./build.sh          build/sloop-x10.apk (Android 1.6 and up, ARMv6)
#   ./build.sh armtest  build/armtest: the sound engines' own tests and cost, on the phone
#   ./build.sh host     build/host_x10, the same port on this Mac (host/host.c)
# Tools (README.md, Building): in toolchain/ here, or where X10_TOOLCHAIN says.
set -e
cd "$(dirname "$0")"
T="${X10_TOOLCHAIN:-toolchain}"; [ ! -d "$T" ] || T="$(cd "$T" && pwd)"; FW=../..
PY="$T/venv/bin/python"; [ -x "$PY" ] || PY=python3
mkdir -p build gen
for g in font:felucca_font icons:felucca_icons tables:felucca_tables samples:felucca_samples drumkits:felucca_drumkits \
         fm6_patches:felucca_fm6 logo:sloop_logo; do
    [ "gen/${g#*:}.h" -nt "$FW/tools/gen_${g%:*}.py" ] || "$PY" "$FW/tools/gen_${g%:*}.py" "$PWD/gen/${g#*:}.h"
done
# the firmware's src/ beside the phone's hal/: some of its files say "../hal/fm1_usb.h"
rm -rf fw; mkdir -p fw/src fw/hal
for f in "$FW"/firmware/src/*; do ln -s "../../$f" fw/src/; done
rm fw/src/seq.c; python3 patch_seq.py "$FW/firmware/src/seq.c" fw/src/seq.c      # (recording over a late sound path)
for f in hal/*; do ln -s "../../$f" fw/hal/; done
INC="-Ifw/hal -Isrc -Igen -Ifw/src"
if [ "$1" = host ]; then
    clang -std=gnu99 -O2 -w $INC "-Dsection(x)=used" host/rec_test.c -o build/rec_test -lpthread
    clang -std=gnu99 -O2 -w $INC "-Dsection(x)=used" host/ghost_test.c -o build/ghost_test -lpthread
    exec clang -std=gnu99 -O2 -w $INC "-Dsection(x)=used" src/x10_port.c host/host.c -o build/host_x10 -lpthread
fi
NDK="$T/ndk/android-ndk-r10e"; BT="$T/sdk/build-tools/android-9"; PLAT="$T/sdk/platforms/android-2.1_r03-linux/android.jar"
JAVAC="$(find "$T/jdk" -name javac -path '*bin*' 2>/dev/null | grep -v /jre/ | head -1)"
[ -z "$JAVAC" ] || JAVA_HOME="$(cd "$(dirname "$JAVAC")/.." && pwd)"
[ -x "$JAVA_HOME/bin/javac" ] || { echo "build.sh: no JDK 8 in $T/jdk, nor in JAVA_HOME"; exit 1; }
export JAVA_HOME
export PATH="$JAVA_HOME/bin:$PATH"
case "$(uname -s)" in Darwin) HOST=darwin-x86_64 ;; *) HOST=linux-x86_64 ;; esac
CC="$NDK/toolchains/arm-linux-androideabi-4.9/prebuilt/$HOST/bin/arm-linux-androideabi-gcc"
SYS="--sysroot=$NDK/platforms/android-4/arch-arm"
# the MSM7227 is an ARM1136: ARMv6, no Thumb-2, no NEON; ARM code, its own schedule
ARCH="-march=armv6 -mtune=arm1136jf-s -marm -mno-unaligned-access -mfpu=vfp -mfloat-abi=softfp"
APK=build/sloop-x10.apk; AT=build/armtest
# EMU=1: for the 2.1 emulator, which is an ARM926 (ARMv5)
[ -z "$EMU" ] || { ARCH="-march=armv5te -marm -mfpu=vfp -mfloat-abi=softfp"; APK=build/sloop-emu.apk; AT=build/armtest-emu; }
# ABOUT shows the build's date: the day the sources last changed, so that the same sources give the same app
DAY="$(LC_ALL=C git log -1 --format=%cd --date=format:'%b %e %Y' -- "$FW/firmware" src hal app patch_seq.py 2>/dev/null)" || DAY=
[ -n "$DAY" ] || DAY="$(LC_ALL=C date '+%b %e %Y')"
OPT="${OPT:--O3 -fno-strict-aliasing -fomit-frame-pointer}"
L=build/apk/lib/armeabi
if [ "$1" = armtest ]; then                      # host/armtest.c, for a shell on the phone
    sed 's/^int main(int argc/int regress_main(int argc/' "$FW/tests/regress.c" > build/regress_x10.c
    exec "$CC" "$SYS" $ARCH -std=gnu99 $OPT -w -Ibuild -Igen -I"$FW/tests" -I"$FW/firmware/src" -I"$FW/firmware/hal" host/armtest.c -o $AT -lm
fi
rm -rf build/apk build/classes; mkdir -p $L build/classes
native() {
    set -e
    if [ $HOST = linux-x86_64 ]; then            # a Mac's qsort for the compiler: the same code as there (gcc_sort.c)
        cc -O2 -w -fPIC -shared -fno-builtin gcc_sort.c -o build/gcc_sort.so
        export LD_PRELOAD="$PWD/build/gcc_sort.so"
    fi
    "$CC" "$SYS" $ARCH -std=gnu99 $OPT -w "-D__DATE__=\"$DAY\"" -fPIC -fvisibility=hidden $INC -shared -Wl,-soname,libsloop.so -Wl,--no-undefined \
        src/x10_port.c src/x10_android.c -o $L/libsloop.so -llog -lc -lm
    "$CC" "$SYS" $ARCH -std=gnu99 -Os -w -Isrc src/helper.c -o $L/libsloophelper.so
    "${CC%gcc}strip" --strip-unneeded $L/*.so
}
java_part() {
    set -e
    javac -nowarn -Xlint:-options -source 1.6 -target 1.6 -bootclasspath "$PLAT" -d build/classes app/java/org/sloop/x10/*.java
    "$BT/dx" --dex --output=build/apk/classes.dex build/classes
}
native & N=$!
java_part & J=$!
wait $N; wait $J
"$BT/aapt" package -f -M app/AndroidManifest.xml -S app/res -I "$PLAT" -F build/u.apk
(cd build/apk && zip -q -r ../u.apk classes.dex lib)
KS=build/debug.keystore
[ -f $KS ] || keytool -genkeypair -keystore $KS -storepass android -keypass android -alias sloop -dname "CN=SLOOP X10" \
    -keyalg RSA -keysize 1024 -sigalg SHA1withRSA -validity 10000 2>/dev/null
# (Android 2.1 checks SHA-1 / MD5 signatures only)
jarsigner -keystore $KS -storepass android -digestalg SHA1 -sigalg MD5withRSA build/u.apk sloop >/dev/null
"$BT/zipalign" -f 4 build/u.apk $APK
rm -f build/u.apk
ls -la $APK $L
