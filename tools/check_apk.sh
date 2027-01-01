#!/usr/bin/env bash
# Checks an APK has what the game needs: the ABIs, the native libraries, the assets, minSdk 21, a valid signature,
# and that every symbol the 32-bit library imports exists in the Android 5.0 (API 21) system libraries or the bundled
# C++ runtime. Usage: check_apk.sh app.apk   (needs ANDROID_HOME with build-tools 36.0.0 and NDK 27.0.12077973)
set -euo pipefail
APK=$1
BT="$ANDROID_HOME/build-tools/36.0.0"
NDK="$ANDROID_HOME/ndk/27.0.12077973/toolchains/llvm/prebuilt/linux-x86_64"
NM="$NDK/bin/llvm-nm"
STUBS="$NDK/sysroot/usr/lib/arm-linux-androideabi/21"
LIST=$(unzip -l "$APK")
for f in lib/arm64-v8a/libsaltmarket.so lib/armeabi-v7a/libsaltmarket.so lib/x86_64/libsaltmarket.so \
         assets/models.bin assets/labels.png assets/shaders/world.frag assets/shaders/common.glsl AndroidManifest.xml classes.dex; do
    grep -q " $f\$" <<<"$LIST" || { echo "APK is missing $f"; exit 1; }
done
BADGING=$("$BT/aapt" dump badging "$APK")
grep -q "sdkVersion:'21'" <<<"$BADGING" || { echo "minSdk is not 21"; exit 1; }
grep -q "native-code: 'arm64-v8a' 'armeabi-v7a' 'x86_64'" <<<"$BADGING" || { echo "native code is not arm64-v8a, armeabi-v7a and x86_64"; exit 1; }
"$BT/apksigner" verify "$APK" && echo "signature ok"

# Every symbol the 32-bit library needs from the system must exist at API 21.
WORK=$(mktemp -d)
unzip -q -o "$APK" 'lib/armeabi-v7a/*' -d "$WORK"
LIB="$WORK/lib/armeabi-v7a/libsaltmarket.so"
"$NM" -D --undefined-only "$LIB" | awk '$1=="U"{print $NF}' | sed 's/@.*//' | sort -u > "$WORK/needed.txt"
: > "$WORK/provided.txt"
for name in libc.so libm.so libdl.so liblog.so libandroid.so libEGL.so libGLESv3.so libjnigraphics.so libOpenSLES.so; do
    lib="$STUBS/$name"; [ -f "$lib" ] || { echo "missing API 21 stub $name"; exit 1; }
    "$NM" -D --defined-only "$lib" | awk '{print $NF}' | sed 's/@.*//' >> "$WORK/provided.txt"
done
if unzip -l "$APK" | grep -q 'lib/armeabi-v7a/libc++_shared.so'; then
    unzip -q -o "$APK" 'lib/armeabi-v7a/libc++_shared.so' -d "$WORK"
    "$NM" -D --defined-only "$WORK/lib/armeabi-v7a/libc++_shared.so" | awk '{print $NF}' | sed 's/@.*//' >> "$WORK/provided.txt"
fi
sort -u "$WORK/provided.txt" -o "$WORK/provided.txt"
MISSING=$(comm -23 "$WORK/needed.txt" "$WORK/provided.txt" | grep -v '^_ITM_\|^__gmon_start__\|^__cxa_finalize$' || true)
if [ -n "$MISSING" ]; then echo "symbols not in Android 5.0 (API 21):"; echo "$MISSING"; exit 1; fi
echo "all $(wc -l < "$WORK/needed.txt") imported symbols exist at API 21"
echo "$BADGING" | grep -E "^package|sdkVersion|targetSdkVersion|native-code"
