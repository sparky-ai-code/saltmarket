#!/usr/bin/env bash
# Checks an APK has what the game needs: both ABIs, the native library, the assets, the right minimum SDK,
# and a valid signature. Usage: check_apk.sh app.apk   (needs ANDROID_HOME with build-tools 36.0.0)
set -euo pipefail
APK=$1
BT="$ANDROID_HOME/build-tools/36.0.0"
LIST=$(unzip -l "$APK")
for f in lib/arm64-v8a/libsaltmarket.so lib/x86_64/libsaltmarket.so assets/models.bin assets/labels.png \
         assets/shaders/world.frag assets/shaders/common.glsl AndroidManifest.xml; do
    grep -q " $f\$" <<<"$LIST" || { echo "APK is missing $f"; exit 1; }
done
BADGING=$("$BT/aapt" dump badging "$APK")
grep -q "sdkVersion:'26'" <<<"$BADGING" || { echo "minSdk is not 26"; exit 1; }
grep -q "native-code: 'arm64-v8a' 'x86_64'" <<<"$BADGING" || { echo "native code is not arm64-v8a and x86_64"; exit 1; }
"$BT/apksigner" verify "$APK" && echo "signature ok"
echo "$BADGING" | grep -E "^package|sdkVersion|targetSdkVersion|native-code"
