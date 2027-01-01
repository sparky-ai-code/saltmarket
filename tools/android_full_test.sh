#!/usr/bin/env bash
# Tests the installed game on an emulator, by touch only after the first tap on Play.
#  1. The game's own self-test, started by an intent extra.
#  2. The first day: lift a delivery box, stock a shelf, open the shop, serve a customer at the till, drive the Hermit
#     briefly, and type a shop name on the phone keyboard. Each step is checked against the game's state log.
#  3. Pause, background, force-stop and relaunch, which must find the save.
# Walking and looking are closed loops: a swipe, then the state's position and facing, until the target is reached.
# Every button is tapped where the game says it is drawn. Fails on any crash, shader or OpenGL error, or blank picture.
# Usage: android_ui_test.sh app.apk output_dir
set -uo pipefail
APK=$1; OUT=$2; PKG=com.saltmarket.game; ACT=android.app.NativeActivity
HERE=$(cd "$(dirname "$0")" && pwd)
mkdir -p "$OUT"; FAILS=0; STEP=0
say() { echo "[$(date +%T)] $*"; }
fail() { echo "FAIL: $*"; FAILS=$((FAILS + 1)); }
pass() { echo "ok:   $*"; }
logs() { adb logcat -d -v brief 2>/dev/null; }
state() { logs | grep -o 'state screen=.*' | tail -1; }
buttons() { logs | grep -o 'buttons.*' | tail -1; }
field() { state | grep -o " $1=[^ ]*" | tail -1 | cut -d= -f2; }
num() { awk -v v="${1:-0}" 'BEGIN { printf "%.3f", v / 100 }'; }   # 1/100 metre or radian to a decimal
F() { num "$(field "$1")"; }
wait_state() { local end=$((SECONDS + $2)); while [ $SECONDS -lt $end ]; do state | grep -q "$1" && return 0; sleep 1; done; return 1; }
shot() { STEP=$((STEP + 1)); adb exec-out screencap -p > "$OUT/$(printf '%02d' $STEP)-$1.png"; }
scale() { field scale; }
wpx() { awk -v w="$(field W)" -v s="$(scale)" 'BEGIN { printf "%d", w * s }'; }
hpx() { awk -v h="$(field H)" -v s="$(scale)" 'BEGIN { printf "%d", h * s }'; }
px() { awk -v v="$1" -v s="$(scale)" 'BEGIN { printf "%d", v * s }'; }
tap_px() { adb shell input tap "$1" "$2"; sleep 1; }
# A canvas point on the fixed layer (buttons, HUD), and a point on the page, which the page offset moves.
tap_c() { tap_px "$(px "$1")" "$(px "$2")"; }
tap_page() { tap_px "$(px "$1")" "$(awk -v y="$2" -v o="$(field oy)" -v s="$(scale)" 'BEGIN { printf "%d", (y - o) * s }')"; }
swipe_px() { adb shell input swipe "$1" "$2" "$3" "$4" "$5"; }
hold_btn() { local p; p=$(btn_point "$1") || { fail "no button named $1 on screen"; return 1; }; adb shell input swipe ${p% *} ${p#* } ${p% *} ${p#* } "$2"; }
btn_point() {  # centre of the named button, in pixels
    local line; line=$(buttons | grep -o "[^ ]*$1@[0-9,]*" | tail -1)
    [ -n "$line" ] || return 1
    local r=${line#*@}; local x=${r%%,*}; r=${r#*,}; local y=${r%%,*}; r=${r#*,}; local w=${r%%,*}; local h=${r#*,}
    awk -v x="$x" -v y="$y" -v w="$w" -v h="$h" -v s="$(scale)" 'BEGIN { printf "%d %d", (x + w / 2) * s, (y + h / 2) * s }'
}
tap_btn() { local p; p=$(btn_point "$1") || { fail "no button named $1 on screen"; return 1; }; adb shell input tap ${p% *} ${p#* }; sleep 1; }
crash_check() {
    local bad; bad=$(logs | grep -E 'FATAL EXCEPTION|Fatal signal|SIGSEGV|SIGABRT|(^|[^a-zA-Z])Shader |OpenGL error|STOPPED:|FATAL' | head -5)
    if [ -n "$bad" ]; then fail "$1: crash or GL error in the log:"; echo "$bad"; else pass "$1: no crash or GL error"; fi
}

# Walks until within 0.4 m of the point (metres), turning first when facing is more than 20 degrees off.
walk_to() {
    local tx=$1 tz=$2 i cmd
    for i in $(seq 1 60); do
        cmd=$(awk -v x="$(F x)" -v z="$(F z)" -v yaw="$(F yaw)" -v tx="$tx" -v tz="$tz" 'BEGIN {
            pi = 3.14159265; dx = tx - x; dz = tz - z; d = sqrt(dx * dx + dz * dz)
            if (d < 0.4) { print "done"; exit }
            df = atan2(dx, dz) - yaw; while (df > pi) df -= 2 * pi; while (df < -pi) df += 2 * pi
            if (df > 0.35 || df < -0.35) { p = -df * 216; if (p > 380) p = 380; if (p < -380) p = -380; printf "turn %d", p }
            else { t = d / 3.1 * 1000 * 2.2; if (t > 3500) t = 3500; if (t < 300) t = 300; printf "walk %d", t }
        }')
        case "$cmd" in
            done) return 0 ;;
            turn*) local p=${cmd#turn }; local sx; sx=$(awk -v w="$(wpx)" 'BEGIN { printf "%d", w * .75 }'); local sy; sy=$(awk -v h="$(hpx)" 'BEGIN { printf "%d", h * .3 }')
                   swipe_px "$sx" "$sy" "$((sx + p))" "$sy" 450 ;;
            walk*) local t=${cmd#walk }; local ax; ax=$(awk -v w="$(wpx)" 'BEGIN { printf "%d", w * .25 }'); local ay; ay=$(awk -v h="$(hpx)" 'BEGIN { printf "%d", h * .55 }')
                   swipe_px "$ax" "$ay" "$ax" "$((ay - $(px 60)))" "$t" ;;
        esac
    done
    fail "could not walk to $tx, $tz"; return 1
}
# Turns the view until the aim is on the point (metres, height metres) and the state reports the kind of target wanted.
aim_at() {
    local tx=$1 ty=$2 tz=$3 kind=$4 i delta
    for i in $(seq 1 25); do
        delta=$(awk -v x="$(F x)" -v z="$(F z)" -v yaw="$(F yaw)" -v pitch="$(F pitch)" -v tx="$tx" -v ty="$ty" -v tz="$tz" 'BEGIN {
            pi = 3.14159265; dx = tx - x; dz = tz - z; d = sqrt(dx * dx + dz * dz); dy = ty - 1.62
            dyaw = atan2(dx, dz) - yaw; while (dyaw > pi) dyaw -= 2 * pi; while (dyaw < -pi) dyaw += 2 * pi
            dpitch = atan2(dy, d) - pitch
            printf "%.4f %.4f", dyaw, dpitch
        }')
        local dyaw=${delta% *} dpitch=${delta#* }
        if awk -v a="$dyaw" -v b="$dpitch" 'BEGIN { exit !(a * a < .0025 && b * b < .0025) }' && [ "$(field target)" = "$kind" ]; then return 0; fi
        local h; h=$(awk -v d="$dyaw" 'BEGIN { printf "%d", -d * 216 }'); local v; v=$(awk -v d="$dpitch" 'BEGIN { printf "%d", -d * 216 }')
        local sx; sx=$(awk -v w="$(wpx)" 'BEGIN { printf "%d", w * .75 }'); local sy; sy=$(awk -v h="$(hpx)" 'BEGIN { printf "%d", h * .4 }')
        swipe_px "$sx" "$sy" "$((sx + h))" "$((sy + v))" 400
    done
    fail "could not aim at $tx, $ty, $tz (wanted target $kind, have $(field target))"; return 1
}
# Drags the page up, from the right-hand side of the screen, so that the lower part can be reached.
pan_up() { local x=$1 sy ey; sy=$(awk -v h="$(hpx)" 'BEGIN { printf "%d", h * .7 }'); ey=$(awk -v h="$(hpx)" 'BEGIN { printf "%d", h * .1 }'); swipe_px "$x" "$sy" "$x" "$ey" 500; sleep 1; }
# Waits for a field to reach a value, reading the latest state each second.
expect() { local end=$((SECONDS + $3)); while [ $SECONDS -lt $end ]; do [ "$(field "$1")" = "$2" ] && return 0; sleep 1; done; return 1; }
expect_some() { local end=$((SECONDS + $3)); while [ $SECONDS -lt $end ]; do [ -n "$(field "$1")" ] && [ "$(field "$1")" != "0" ] && [ "$(field "$1")" != "-1" ] && return 0; sleep 1; done; return 1; }

say "install"
adb install -r "$APK" > "$OUT/install.txt" 2>&1 || { fail "install"; cat "$OUT/install.txt"; exit 1; }
adb shell settings put system accelerometer_rotation 0
adb shell settings put system user_rotation 1

say "built-in self-test, run inside the app"
adb logcat -c; adb shell am force-stop "$PKG"; adb shell am start -n "$PKG/$ACT" --es saltmarket.mode --selftest > /dev/null
end=$((SECONDS + 420)); while [ $SECONDS -lt $end ] && ! logs | grep -q 'exit '; do sleep 2; done
logs | grep -E ' FAIL|checks FAILED' > "$OUT/selftest-failures.txt"
if logs | grep -q 'all checks passed' && [ ! -s "$OUT/selftest-failures.txt" ]; then pass "self-test passed"; else fail "self-test"; cat "$OUT/selftest-failures.txt"; fi
logs > "$OUT/logcat-selftest.txt"; crash_check "self-test"

say "the first day, by touch"
adb logcat -c; adb shell am force-stop "$PKG"; adb shell am start -n "$PKG/$ACT" > /dev/null
wait_state 'screen=title' 150 || fail "the title screen never showed"
sleep 2; shot title
tap_c 230 368                                             # Play
sleep 1; tap_c "$(awk -v w="$(field W)" 'BEGIN { printf "%.1f", w / 2 + 218 }')" 320; sleep 1   # Open a shop, first slot
wait_state 'screen=play' 60 || fail "the shop did not open"
sleep 2; shot shop-open

# Lift a delivery box
walk_to 4.0 -2.0; walk_to 4.0 0.6
walk_to "$(F bx)" "$(awk -v z="$(F bz)" 'BEGIN { printf "%.3f", z - 1.0 }')"
aim_at "$(F bx)" "$(F by)" "$(F bz)" 1 && tap_btn Tap
if expect holding 1 10; then pass "lifted a delivery box by touch"; else fail "the box was not lifted"; fi
shot lifted

# Stock a shelf
walk_to "$(F sx)" "$(F sz)"
aim_at "$(F ax)" "$(F ay)" "$(F az)" 2 && hold_btn Tap 3000
if [ "$(field stock)" -gt 0 ] 2>/dev/null; then pass "stocked a shelf by holding Tap (stock $(field stock))"; else fail "the shelf was not stocked"; fi
if [ "$(field holding)" = "1" ]; then tap_btn Set_down; expect holding 0 8 || fail "could not set the empty box down"; fi
shot stocked

# Open the shop with the window sign
walk_to 2.35 1.2
aim_at 2.35 1.6 -0.02 5 && tap_btn Use
if expect open 1 10; then pass "opened the shop by the window sign"; else fail "the shop did not open"; fi

# Serve a customer at the till
walk_to "$(F csx)" "$(F csz)"
aim_at "$(F cax)" "$(F cay)" "$(F caz)" 4 && tap_btn Use
expect till 0 8 && pass "took over the till" || fail "could not take over the till"
served0=$(field served); end=$((SECONDS + 420))
while [ $SECONDS -lt $end ] && [ "$(field served)" = "$served0" ]; do
    case "$(field till)" in
        2) tap_btn Scan ;;
        3)
            if [ "$(field card)" = "1" ]; then
                cx=$(awk -v w="$(field W)" 'BEGIN { printf "%.1f", w / 2 - 440 }'); total=$(field total)
                pan_up 548
                for ((k = 0; k < ${#total}; k++)); do d=${total:k:1}; idx=$(( d == 0 ? 10 : d - 1 )); tap_page "$(awk -v c="$cx" -v i="$idx" 'BEGIN { printf "%.1f", c + 26 + (i % 3) * 85 + 39 }')" "$(awk -v i="$idx" 'BEGIN { printf "%.1f", 470 + int(i / 3) * 78 + 32 }')"; done
                tap_page "$(awk -v c="$cx" 'BEGIN { printf "%.1f", c + 26 + 2 * 85 + 39 }')" "$(awk 'BEGIN { printf "%.1f", 470 + 3 * 78 + 32 }')"
            else
                pan_up 548
                cx=$(awk -v w="$(field W)" 'BEGIN { printf "%.1f", w / 2 - 440 }')
                tap_page "$(awk -v c="$cx" 'BEGIN { printf "%.1f", c + 255 }')" "$(awk 'BEGIN { printf "%.1f", 330 + 372 }')"      # Exact
                tap_page "$(awk -v c="$cx" 'BEGIN { printf "%.1f", c + 496 }')" "$(awk 'BEGIN { printf "%.1f", 330 + 372 }')"      # Hand over change
            fi ;;
        *) sleep 2 ;;
    esac
    sleep 1
done
if [ "$(field served)" != "$served0" ]; then pass "served a customer at the till (served $(field served), money $(field money))"; else fail "no customer was served"; fi
shot served

# Drive the Hermit briefly
walk_to 4.0 0.6; walk_to 4.0 -4.5; walk_to "$(awk -v x="$(F tx)" 'BEGIN { printf "%.3f", x + 1.8 }')" "$(F tz)"
aim_at "$(F tx)" 0.8 "$(F tz)" 8 && tap_btn Use
if expect drv 0 10; then pass "got in the Hermit"; else fail "did not get in the Hermit"; fi
x0=$(F tx); swipe_px "$(awk -v w="$(wpx)" 'BEGIN { printf "%d", w * .25 }')" "$(awk -v h="$(hpx)" 'BEGIN { printf "%d", h * .55 }')" "$(awk -v w="$(wpx)" 'BEGIN { printf "%d", w * .25 }')" "$(awk -v h="$(hpx)" -v s="$(scale)" 'BEGIN { printf "%d", h * .55 - 60 * s }')" 3000; sleep 1
x1=$(F tx); if awk -v a="$x0" -v b="$x1" 'BEGIN { exit !((b - a) * (b - a) > .25) }'; then pass "drove the Hermit ($x0 to $x1)"; else fail "the Hermit did not move ($x0 to $x1)"; fi
shot driving
tap_btn Use; expect drv -1 8 && pass "got out of the Hermit" || fail "did not get out"

# Type a shop name on the phone's keyboard, and repaint the sign
tap_btn Office; wait_state 'panel=computer' 15 || fail "the office did not open"
pan_up 895; sleep 1
cw=$(awk -v w="$(field W)" 'BEGIN { printf "%.1f", (w - (w - 60 > 1240 ? 1240 : w - 60)) / 2 }')
tap_page "$(awk -v c="$cw" 'BEGIN { printf "%.1f", c + 103 }')" 465          # The shop tab
expect kb 1 10 && pass "phone keyboard opened for the name" || fail "keyboard did not open"
for ((k = 0; k < 12; k++)); do adb shell input keyevent KEYCODE_DEL; done
adb shell input text Gull; sleep 2
tap_page "$(awk -v c="$cw" 'BEGIN { printf "%.1f", c + 236 + 394 + 80 }')" 218   # Repaint sign
if expect shop Gull 10; then pass "typed and repainted the shop name: $(field shop)"; else fail "shop name is $(field shop)"; fi
shot office-typed
adb shell input keyevent KEYCODE_BACK; sleep 2

# Pause, then background, force-stop and relaunch: the shop must come back
tap_btn Pause; wait_state 'panel=pause' 15 && pass "pause menu opens" || fail "pause menu did not open"
shot pause
tap_c "$(awk -v w="$(field W)" 'BEGIN { printf "%.1f", w / 2 }')" 312   # Back to work
wait_state 'panel=none' 15 || fail "back to work did not close the menu"
money_before=$(field money); day_before=$(field day); shop_before=$(field shop)
adb shell input keyevent KEYCODE_HOME; sleep 4
adb shell am start -n "$PKG/$ACT" > /dev/null
wait_state 'panel=pause' 30 && pass "back from the background, paused" || fail "no return from the background"
if [ "$(field money)" = "$money_before" ] && [ "$(field day)" = "$day_before" ]; then pass "shop kept across the background"; else fail "shop changed in the background"; fi
shot background
adb shell am force-stop "$PKG"; sleep 2; adb logcat -c; adb shell am start -n "$PKG/$ACT" > /dev/null
wait_state 'screen=title' 90 || fail "title after force-stop"
tap_c 230 368; sleep 1; tap_c "$(awk -v w="$(field W)" 'BEGIN { printf "%.1f", w / 2 + 120 }')" 320; sleep 1   # Continue, first slot
wait_state 'screen=play' 60 || fail "the saved shop did not load"
if [ "$(field money)" = "$money_before" ] && [ "$(field day)" = "$day_before" ] && [ "$(field shop)" = "$shop_before" ]; then pass "save found after force-stop and relaunch (shop $shop_before)"; else fail "save differs: money $(field money) shop $(field shop), expected $money_before $shop_before"; fi
shot relaunched
crash_check "whole run"

say "picture checks"
for f in "$OUT"/*.png; do
    if python3 "$HERE/check_screen.py" "$f" > /dev/null; then pass "$(basename "$f") has a picture"; else fail "$(basename "$f") is blank or missing"; fi
done
logs > "$OUT/logcat.txt"
adb shell am force-stop "$PKG"
say "$FAILS failure(s)"
[ "$FAILS" -eq 0 ]
