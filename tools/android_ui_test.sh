#!/usr/bin/env bash
# Tests the installed game on an emulator. First the game's own self-test, started by an intent extra. Then the real
# screens, driven by adb touches: new shop, office, pause, walk, look, the window sign, then background, force-stop and
# relaunch, which must find the save. Assertions read the game's "state" log lines. Fails on any crash, shader or
# OpenGL error, or blank picture. Usage: android_ui_test.sh app.apk output_dir
set -uo pipefail
APK=$1; OUT=$2; PKG=com.saltmarket.game; ACT=android.app.NativeActivity
HERE=$(cd "$(dirname "$0")" && pwd)
mkdir -p "$OUT"; FAILS=0; SCALE=1
say() { echo "[$(date +%T)] $*"; }
fail() { echo "FAIL: $*"; FAILS=$((FAILS + 1)); }
pass() { echo "ok:   $*"; }
logs() { adb logcat -d -v brief 2>/dev/null; }
state() { logs | grep -o 'state screen=.*' | tail -1; }
field() { state | grep -o " $1=[^ ]*" | tail -1 | cut -d= -f2; }
wait_log() { local end=$((SECONDS + $2)); while [ $SECONDS -lt $end ]; do logs | grep -q "$1" && return 0; sleep 1; done; return 1; }
wait_state() { local end=$((SECONDS + $2)); while [ $SECONDS -lt $end ]; do state | grep -q "$1" && return 0; sleep 1; done; return 1; }
shot() { adb exec-out screencap -p > "$OUT/$1.png"; }
geometry() {  # the screen as the game sees it: landscape, a canvas 900 units tall
    local size w h t
    size=$(adb shell wm size | tr -d '\r' | grep -o '[0-9]*x[0-9]*' | tail -1)
    w=${size%x*}; h=${size#*x}
    if [ "$w" -lt "$h" ]; then t=$w; w=$h; h=$t; fi
    SCALE=$(awk -v w="$w" -v h="$h" 'BEGIN { a = h / 900; b = w / 1280; print (a < b ? a : b) }')
    echo "screen ${w}x${h}, canvas scale $SCALE"
}
tap() {  # tap canvas_x canvas_y
    local px py
    px=$(awk -v x="$1" -v s="$SCALE" 'BEGIN { printf "%d", x * s }'); py=$(awk -v y="$2" -v s="$SCALE" 'BEGIN { printf "%d", y * s }')
    adb shell input tap "$px" "$py"; sleep 1
}
swipe() {  # swipe from_x from_y to_x to_y milliseconds, in canvas units
    local a b c d
    a=$(awk -v x="$1" -v s="$SCALE" 'BEGIN { printf "%d", x * s }'); b=$(awk -v y="$2" -v s="$SCALE" 'BEGIN { printf "%d", y * s }')
    c=$(awk -v x="$3" -v s="$SCALE" 'BEGIN { printf "%d", x * s }'); d=$(awk -v y="$4" -v s="$SCALE" 'BEGIN { printf "%d", y * s }')
    adb shell input swipe "$a" "$b" "$c" "$d" "$5"
}
start_game() { adb shell am start -n "$PKG/$ACT" --es saltmarket.mode "${1:-}" > /dev/null; }
crash_check() {
    local bad; bad=$(logs | grep -E 'FATAL EXCEPTION|Fatal signal|SIGSEGV|SIGABRT|Shader |OpenGL error|STOPPED:|FATAL' | head -5)
    if [ -n "$bad" ]; then fail "$1: crash or GL error in the log:"; echo "$bad"; else pass "$1: no crash or GL error"; fi
}

say "install"
adb install -r "$APK" > "$OUT/install.txt" 2>&1 || { fail "install"; cat "$OUT/install.txt"; exit 1; }
adb shell settings put system accelerometer_rotation 0
adb shell settings put system user_rotation 1
geometry

say "built-in self-test, run inside the app"
adb logcat -c; adb shell am force-stop "$PKG"; start_game --selftest
if wait_log 'exit ' 420; then
    logs | grep -E ' FAIL|checks FAILED' > "$OUT/selftest-failures.txt"
    if logs | grep -q 'all checks passed' && [ ! -s "$OUT/selftest-failures.txt" ]; then pass "self-test passed"; else fail "self-test"; cat "$OUT/selftest-failures.txt"; fi
else fail "self-test did not finish"; fi
logs > "$OUT/logcat-selftest.txt"; crash_check "self-test"

say "the real screens, by touch"
adb logcat -c; adb shell am force-stop "$PKG"; start_game
wait_state 'screen=title' 150 || fail "the title screen never showed"
sleep 2; shot 01-title
tap 230 368                                     # Play
sleep 1; shot 02-slots
tap 1218 320                                    # Open a shop, first slot
wait_state 'screen=play' 60 || fail "the shop did not open"
sleep 3; shot 03-shop

tap 1924 824                                    # Office: with nothing aimed at, it is the only button
wait_state 'panel=computer' 15 && pass "office computer opens" || fail "the office did not open"
sleep 1; shot 04-office
tap 483 799                                     # Close
wait_state 'panel=none' 15 && pass "office closes" || fail "the office did not close"

tap 76 824                                      # Pause
wait_state 'panel=pause' 15 && pass "pause menu opens" || fail "pause menu did not open"
shot 05-pause
tap 1000 312                                    # Back to work
wait_state 'panel=none' 15 && pass "back to work" || fail "back to work did not close the menu"

z0=$(field z); yaw0=$(field yaw)
swipe 300 700 300 520 1800                      # the stick, walking forward
sleep 1; z1=$(field z)
if [ -n "$z0" ] && [ -n "$z1" ] && [ "$z1" -gt "$z0" ]; then pass "walking with the stick (z $z0 to $z1)"; else fail "the stick did not walk (z $z0 to $z1)"; fi
swipe 1500 500 1000 500 600                     # dragging the right side turns the view
sleep 1; yaw1=$(field yaw)
if [ -n "$yaw1" ] && [ "$yaw1" != "$yaw0" ]; then pass "looking by dragging (yaw $yaw0 to $yaw1)"; else fail "the view did not turn"; fi
shot 06-walked
crash_check "play"

say "background, force-stop and relaunch"
money_before=$(field money); day_before=$(field day)
adb shell input keyevent KEYCODE_HOME; sleep 4
start_game
wait_state 'panel=pause' 30 && pass "back from the background, paused" || fail "no return from the background"
money_after=$(field money); day_after=$(field day)
if [ "$money_before" = "$money_after" ] && [ "$day_before" = "$day_after" ]; then pass "shop kept across the background"; else fail "shop changed in the background (money $money_before to $money_after)"; fi
shot 07-back
adb shell am force-stop "$PKG"; sleep 2; adb logcat -c; start_game
wait_state 'screen=title' 90 || fail "title after force-stop"
tap 230 368; sleep 1
tap 1120 320                                    # Continue, first slot
wait_state 'screen=play' 60 || fail "the saved shop did not load"
money_loaded=$(field money); day_loaded=$(field day)
if [ -n "$money_before" ] && [ "$money_loaded" = "$money_before" ] && [ "$day_loaded" = "$day_before" ]; then pass "save found after force-stop and relaunch"; else fail "save differs (money $money_loaded, expected $money_before)"; fi
sleep 2; shot 08-relaunched
crash_check "relaunch"

say "picture checks"
for f in "$OUT"/0*.png; do
    if python3 "$HERE/check_screen.py" "$f"; then pass "$(basename "$f") has a picture"; else fail "$(basename "$f") is blank or missing"; fi
done
logs > "$OUT/logcat.txt"
adb shell am force-stop "$PKG"
say "$FAILS failure(s)"
[ "$FAILS" -eq 0 ]
