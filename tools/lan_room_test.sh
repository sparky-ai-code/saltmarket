#!/usr/bin/env bash
# Ten separate processes in one room: a host and nine guests. Checks that they find each other by discovery, that
# one guest killed frees its slot for a newcomer, that an eleventh is refused as full, and that after the shop is
# frozen every copy of it has the same hash as the host's. Usage: lan_room_test.sh path/to/lan_test [output_dir]
# Set LAN_HOST_EXE to run the host from another build (for example a Windows build under Wine).
set -uo pipefail
EXE=$1; OUT=${2:-lan-room}; HOSTEXE=${LAN_HOST_EXE:-$EXE}
mkdir -p "$OUT"; cd "$OUT"; FAILS=0
fail() { echo "FAIL: $*"; FAILS=$((FAILS + 1)); }
pass() { echo "ok:   $*"; }
export LAN_FREEZE="$PWD/lan.freeze"; rm -f lan.freeze lan.stop
wait_for() { local end=$((SECONDS + $2)); while [ $SECONDS -lt $end ]; do grep -q "$1" "$3" 2>/dev/null && return 0; sleep 1; done; return 1; }

"$HOSTEXE" host "$PWD/lan.stop" "$LAN_FREEZE" 900 > host.log 2>&1 & HOST=$!
sleep 2
for n in g1 g2 g3 g4 g5 g6 g7 g8 g9; do
    cmd=""; [ "$n" = g1 ] && cmd=order; [ "$n" = g2 ] && cmd=shop
    "$EXE" guest "$n" "" "$cmd" > "$n.log" 2>&1 & eval "PID_$n=$!"
done
if wait_for 'players=10' 90 host.log; then pass "ten players in the room by discovery"; else fail "the room did not reach ten players"; fi
sleep 10

kill -9 "$PID_g5" 2>/dev/null; wait "$PID_g5" 2>/dev/null
if wait_for 'guests=8' 30 host.log; then pass "killed guest's slot freed (the host dropped it)"; else fail "the host did not drop the killed guest"; fi
"$EXE" guest g10 "" "until-killed" > g10.log 2>&1 & PID_g10=$!
if wait_for 'GUEST g10 joined' 60 g10.log; then pass "a newcomer took the freed slot"; else fail "the newcomer did not join"; fi

"$EXE" guest g11 "" "" > g11.log 2>&1; code=$?
if [ "$code" -eq 3 ] && grep -q 'REFUSED' g11.log; then pass "an eleventh player is refused: $(grep -o 'REFUSED.*' g11.log)"; else fail "the eleventh player was not refused (exit $code)"; cat g11.log; fi

touch "$LAN_FREEZE"; sleep 8
for n in g1 g2 g3 g4 g6 g7 g8 g9; do
    if grep -q "$n PASS" "$n.log" 2>/dev/null; then :; else fail "$n did not reach the frozen shop"; fi
done
# g10 was started with until-killed, so it has no hash; its state is checked through the host instead
kill "$PID_g10" 2>/dev/null; wait "$PID_g10" 2>/dev/null
touch lan.stop; wait "$HOST"; HOSTCODE=$?
[ "$HOSTCODE" -eq 0 ] && grep -q "HOST PASS" host.log && pass "host finished" || fail "host exited with $HOSTCODE"

HOSTHASH=$(grep -o 'HOST frozen hash [0-9a-f]*' host.log | awk '{print $4}')  # the shop as it was when frozen
HASHES=$(grep -ho 'GUEST g[0-9]* HASH [0-9a-f]*' g*.log | awk '{print $4}' | sort -u)
COUNT=$(grep -ho 'GUEST g[0-9]* HASH' g*.log | wc -l)
if [ "$COUNT" -eq 8 ] && [ "$(echo "$HASHES" | wc -l)" -eq 1 ] && [ "$HASHES" = "$HOSTHASH" ]; then
    pass "all $COUNT guests and the host end with the same shop ($HOSTHASH)"
else
    fail "hashes differ: host $HOSTHASH, guests: $(echo $HASHES) ($COUNT reported)"
fi
echo "bytes per second per guest (host log):"; grep 'bytes-per-second' host.log | tail -6
if [ -n "${GITHUB_STEP_SUMMARY:-}" ]; then
    { echo "### LAN room of ten (separate processes)"; echo; echo '```'; grep 'bytes-per-second\|guests=' host.log | tail -12; echo '```'; } >> "$GITHUB_STEP_SUMMARY"
fi
echo "$FAILS failure(s)"
[ "$FAILS" -eq 0 ]
