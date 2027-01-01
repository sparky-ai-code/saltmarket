#!/usr/bin/env bash
# Short emulator test, run on every push. Three new shops, one step each, all by touch on the buttons the game draws
# (the round buttons are named by their words, and the HUD cards are named Office and Pause):
#   1. the title, a new shop, a short walk on the stick, lift a delivery box;
#   2. a box in hand at a shelf, hold Stock to stock it;
#   3. the window sign opens the shop (Open), then Pause by a tap on the clock card.
# Each launch starts the player at the step's spot with the debug extra saltmarket.spot (debug only).
# Fails at the first failed step, and on any crash, shader or OpenGL error, or blank picture.
# Usage: android_ui_test.sh app.apk output_dir
set -uo pipefail
APK=$1; OUT=$2; PKG=com.saltmarket.game; ACT=android.app.NativeActivity
HERE=$(cd "$(dirname "$0")" && pwd); mkdir -p "$OUT"; N=0
logs() { adb logcat -d -v brief 2>/dev/null; }
state() { logs | grep -o 'state screen=.*' | tail -1; }
field() { state | grep -o " $1=[^ ]*" | tail -1 | cut -d= -f2; }
buttons() { logs | grep -o 'buttons.*' | tail -1; }
# a failed step leaves its last state and button lines in the log, and a picture of the screen
# the game's own lines and any crash, so a game that stopped at start-up says why (its "STOPPED:" line and fatal messages)
app_log() {
    echo "game running: $(adb shell pidof com.saltmarket.game 2>/dev/null | tr -d '\r' || true)"
    logs | grep -E '/Saltmarket|AndroidRuntime|FATAL|DEBUG|am_crash|am_proc_died|am_kill' > "$OUT/game-log.txt"
    head -40 "$OUT/game-log.txt"; echo '...'; tail -150 "$OUT/game-log.txt"
}
fail() { echo "FAIL: $*"; echo "last: $(state)"; echo "last: $(buttons)"; echo "--- the game's log:"; app_log; shot failed 2>/dev/null; exit 1; }
ok() { echo "ok: $*"; }
# waits at most $2 seconds for the command $1 to succeed
wait_for() { local end=$((SECONDS + $2)); while [ $SECONDS -lt $end ]; do eval "$1" && return 0; sleep 1; done; return 1; }
shot() { N=$((N + 1)); adb exec-out screencap -p > "$OUT/$(printf %02d $N)-$1.png"; }
px() { awk -v v="$1" -v s="$(field scale)" 'BEGIN { printf "%d", v * s }'; }
tap_c() { adb shell input tap "$(px "$1")" "$(px "$2")"; sleep 1; }          # a point on the fixed layer, in game units
# taps the named button where it is drawn; gives up after $2 seconds
tap_btn() {
    local end=$((SECONDS + ${2:-4})) line
    while [ $SECONDS -lt $end ]; do
        line=$(buttons | grep -o "$1@[0-9,]*" | tail -1)
        if [ -n "$line" ]; then
            IFS=, read -r x y w h <<<"${line#*@}"
            adb shell input tap "$(awk -v v="$x" -v w="$w" -v s="$(field scale)" 'BEGIN { printf "%d", (v + w / 2) * s }')" \
                                "$(awk -v v="$y" -v h="$h" -v s="$(field scale)" 'BEGIN { printf "%d", (v + h / 2) * s }')"
            sleep 1; return 0
        fi
        sleep 1
    done
    return 1
}
# hold a button for $2 milliseconds
hold_btn() {
    local line x y w h; line=$(buttons | grep -o "$1@[0-9,]*" | tail -1); [ -n "$line" ] || return 1
    IFS=, read -r x y w h <<<"${line#*@}"
    local px_x py_y; px_x=$(awk -v v="$x" -v w="$w" -v s="$(field scale)" 'BEGIN { printf "%d", (v + w / 2) * s }')
    py_y=$(awk -v v="$y" -v h="$h" -v s="$(field scale)" 'BEGIN { printf "%d", (v + h / 2) * s }')
    adb shell input swipe "$px_x" "$py_y" "$px_x" "$py_y" "$2"
}
# a new shop: tap Play, then Open a shop on the first empty slot
new_shop() {
    wait_for 'state | grep -q "screen=title"' 60 || fail "the title screen did not show"
    shot title
    tap_c 230 368                                                   # Play
    wait_for 'state | grep -q "screen=slots"' 8 || fail "the slot screen did not show"
    tap_c "$(awk -v w="$(field W)" 'BEGIN { print w / 2 + 218 }')" 320   # Open a shop
    wait_for 'state | grep -q "screen=play"' 10 || fail "the shop did not start"
    sleep 2; shot opened
}
launch() {  # a clean start with one debug spot ("" for none)
    adb logcat -c; adb shell am force-stop "$PKG"; adb shell pm clear "$PKG" > /dev/null
    adb shell am start -n "$PKG/$ACT" --es saltmarket.spot "$1" > /dev/null
}

adb install -r "$APK" > "$OUT/install.txt" 2>&1 || fail "install: $(cat "$OUT/install.txt")"
adb shell settings put system accelerometer_rotation 0
adb shell settings put system user_rotation 1

say() { echo "[$(date +%T)] $*"; }
say "1. title, new shop, lift a box, walk with it"
launch lift; new_shop; ok "new shop started"
# the lift comes first: a walk turns the player away from the box, which the aim then loses
wait_for 'buttons | grep -q "Lift@"' 6 || fail "no Lift button: no box in reach from the lift spot"
# the held tap is tried again if the box is not in hand three seconds later; every miss is logged with the game's
# touch counters (hits = button touches the game saw, mouse = its left button), so a real miss can be told apart
lift_box() {
    local n; for n in 1 2 3; do
        hold_btn Lift 300
        wait_for 'state | grep -q "holding=1"' 3 && return 0
        echo "lift attempt $n did not take: $(state | grep -o ' holding=[0-9]*\| hits=[0-9]*\| mouse=[0-9]*' | tr -d '\n')"
    done; return 1
}
lift_box || fail "the box was not lifted"
ok "lifted a delivery box"; shot lifted
# with the box in hand, the stick is pushed up and held for three seconds: a frame-starved emulator still gets the whole push
x0=$(field x); z0=$(field z)
ax=$(awk -v w="$(field W)" 'BEGIN { print w * .25 }'); ay=$(awk -v h="$(field H)" 'BEGIN { print h * .55 }')
adb shell input swipe "$(px "$ax")" "$(px "$ay")" "$(px "$ax")" "$(px "$(awk -v y="$ay" 'BEGIN { print y - 60 }')")" 3000
moved() { awk -v ax="${x0:-0}" -v az="${z0:-0}" -v bx="$(field x)" -v bz="$(field z)" 'BEGIN { exit !((bx - ax) ^ 2 + (bz - az) ^ 2 > .0025) }'; }
wait_for moved 6 && ok "walked on the stick (x $x0 z $z0 to x $(field x) z $(field z))" || fail "the stick did not walk (x $x0 z $z0)"
shot walking

say "2. stock a shelf"
launch stock; new_shop
wait_for 'buttons | grep -q "Stock@"' 6 || fail "no Stock button at the shelf"
hold_btn Stock 3000
wait_for 'test "$(field stock)" -gt 0' 4 && ok "stocked the shelf (stock $(field stock))" || fail "the shelf was not stocked"
shot stocked

say "3. open the shop and pause"
launch sign; new_shop
tap_btn Open 5 || fail "no Open button at the sign"
wait_for 'test "$(field open)" = 1' 4 && ok "opened the shop" || fail "the shop did not open"
tap_btn Pause 5 || fail "no Pause card on the clock"
wait_for 'state | grep -q "panel=pause"' 4 && ok "paused" || fail "the pause menu did not open"
shot paused

say "checks"
bad=$(logs | grep -E 'FATAL EXCEPTION|Fatal signal|SIGSEGV|SIGABRT|(^|[^a-zA-Z])Shader |OpenGL error|STOPPED:|FATAL' | head -5)
[ -z "$bad" ] || { echo "$bad"; fail "crash or GL error in the log"; }
ok "no crash or GL error"
for f in "$OUT"/*.png; do python3 "$HERE/check_screen.py" "$f" > /dev/null || fail "$(basename "$f") is blank"; done
ok "pictures are not blank"
logs > "$OUT/logcat.txt"; adb shell am force-stop "$PKG"
echo "all short checks passed"
