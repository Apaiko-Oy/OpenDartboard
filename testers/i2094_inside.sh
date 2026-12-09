#!/bin/bash
# turnaus#2094, inside the container: build/opendartboard on rig-20260918, three runs.
#
#   check     the whole clip, OD_GREY_CHECK unset: the tree's rule
#   off       the whole clip, OD_GREY_CHECK=off: the CONTROL, the detector before #2094
#   held      unset, with every camera unplugged from read 40 for 150 s
#             (OD_BLIND_AFTER=40 OD_BLIND_FOR_MS=150000, #899's instrumentation): a board that
#             stays up long enough for its check. The calibration's 30 reads come first
#             (rig-20260918 takes no further look), so it seals what `check` seals. A replay of the clip ends in about 45 s,
#             not long enough for three fits (measured: one camera in 31 s, then the clip
#             ended, under a file replay and under OD_REALTIME_REPLAY=on alike)
#   stopped   OD_MAX_CYCLES=1, unset: a board that stops while its check is still fitting
#
# What is asserted, by label:
#
#   started   the held run says once which cameras it checks, and they are exactly the
#             cameras GEOMETRY SEALED says are scoring (every one of rig-20260918's is
#             calibrated by colour)
#   checked   in the held run, one GREY CHECK line per such camera, naming as the
#             colour bull the bull its GEOMETRY SEALED entry holds, with the fit within 6 px
#             of it, a doubles ring within 20 px on average, and a match at or over 0.80 --
#             the trial's lit pictures read 0.94..0.97 and a picture with no board
#             0.24..0.33. The ring's bound is loose on purpose: the two methods' rings are
#             known to differ by a few per cent (docs/rig.md, turnaus#2093), which is what
#             the line is there to record; 20 px only says the two rings are one board's
#   off       OD_GREY_CHECK=off says nothing about a check
#   unchanged the check, off and held runs seal the same geometry; check and off publish the same
#             SCORE lines, byte for byte with `Processing: N ms` taken out
#   stopped   the start that stops after one cycle says which cameras were not checked,
#             exits 0, and takes no more than 15 s longer than the same start under
#             OD_GREY_CHECK=off
#
# MEASURED, not asserted: each fit's `in N s`, the two whole-clip runs' wall time and the
# median `Processing: N ms` of their SCORE lines, and the two one-cycle starts' wall time.
#
# The script ends on `exit`, never on an `echo`: #1463, #1479.
set -u

BIN=/app/build/opendartboard
RUN=/run2094
FIX=/app/mocks/rig-20260918
FAIL=0
say() { echo "$1"; [ "$2" = ok ] || FAIL=$((FAIL + 1)); }

if [ ! -x $BIN ]; then
  echo "FAIL no $BIN -- a fresh worktree has none. Build it: testers/run_all.sh 2094-greycheck"
  exit 1
fi
NEWEST=$(find /app/src /app/CMakeLists.txt -newer $BIN 2>/dev/null | head -5)
if [ -n "$NEWEST" ]; then
  echo "FAIL $BIN is OLDER than the source it is supposed to be measuring:"
  echo "$NEWEST"
  exit 1
fi

# $1 name, $2 OD_MAX_CYCLES, $3.. extra env. Leaves $RUN/$1.txt and $RUN/$1.wall.
detector() {
  local name="$1" cycles="$2"
  shift 2
  mkdir -p "$RUN/$name.wd" && cd "$RUN/$name.wd" || exit 2
  local t0 t1 rc
  t0=$(date +%s.%N)
  env -u OD_GREY_CHECK OD_MAX_CYCLES="$cycles" OD_GEO_SCORE=on "$@" timeout 1200 $BIN \
    --cams "$FIX/cam_1.mp4,$FIX/cam_2.mp4,$FIX/cam_3.mp4" --width 1280 --height 720 \
    > "$RUN/$name.raw" 2>&1
  rc=$?
  t1=$(date +%s.%N)
  cd / || exit 2
  sed 's/\x1b\[[0-9;]*m//g' "$RUN/$name.raw" > "$RUN/$name.txt"
  rm -f "$RUN/$name.raw"
  awk -v a="$t0" -v b="$t1" 'BEGIN { printf "%.1f\n", b - a }' > "$RUN/$name.wall"
  echo "detector $name rc=$rc wall=$(cat "$RUN/$name.wall")s lines=$(wc -l < "$RUN/$name.txt")"
  echo "$rc" > "$RUN/$name.rc"
}

sealed() { grep -a -m1 'GEOMETRY SEALED:' "$RUN/$1.txt" | sed 's/.*GEOMETRY SEALED: //'; }
scoring_cameras() { # the cameras GEOMETRY SEALED says are scoring, "1 2 3"
  sealed "$1" | grep -oE 'camera [0-9]+ index=[0-9]+ scoring=1' | awk '{ print $2 }' | tr '\n' ' ' | sed 's/ $//'
}
sealed_bull() { # $1 run, $2 camera -> x,y
  sealed "$1" | grep -oE "camera $2 index=[0-9]+ scoring=[01] bull=[0-9-]+,[0-9-]+" | sed 's/.*bull=//'
}
scores() { grep -a 'SCORE:' "$RUN/$1.txt" | sed 's/Processing: [0-9.]* *ms//g'; }
median_ms() {
  grep -a -oE 'Processing: [0-9.]+ *ms' "$RUN/$1.txt" | grep -oE '[0-9.]+' | sort -n |
    awk '{ v[NR] = $1 } END { if (NR) print v[int((NR + 1) / 2)]; else print "none" }'
}

echo "=== the runs ================================================================="
detector check 0
detector off 0 OD_GREY_CHECK=off
detector held 0 OD_BLIND_AFTER=40 OD_BLIND_FOR_MS=150000
detector stopped 1
detector stopped_off 1 OD_GREY_CHECK=off

echo
echo "=== started =================================================================="
SCORING=$(scoring_cameras held)
START=$(grep -a 'GREY CHECK: camera(s) .*, calibrated by colour, are fitted again' "$RUN/held.txt")
NAMED=$(sed -n 's/.*GREY CHECK: camera(s) \(.*\), calibrated by colour, are fitted again.*/\1/p' <<< "$START" | tr -d ',')
if [ -n "$SCORING" ] && [ "$(wc -l <<< "$START")" = 1 ] && [ "$NAMED" = "$SCORING" ]; then
  say "OK   started the check names camera(s) $NAMED, the cameras the seal scores with ($SCORING)" ok
else
  say "FAIL started the check named '${NAMED}' ($(grep -a -c 'GREY CHECK: camera(s)' "$RUN/held.txt") start line(s)); the seal scores with '$SCORING'" bad
fi

echo
echo "=== checked =================================================================="
for c in $SCORING; do
  LINE=$(grep -a "GREY CHECK: camera $c, calibrated by colour, checked with the black-and-white fit" "$RUN/held.txt")
  N=$(grep -a -c "GREY CHECK: camera $c, calibrated by colour, checked" "$RUN/held.txt")
  CB=$(sed -n 's/.*bull [0-9.]* px apart (colour (\([0-9.-]*\),\([0-9.-]*\)), fit.*/\1,\2/p' <<< "$LINE")
  APART=$(sed -n 's/.*bull \([0-9.]*\) px apart.*/\1/p' <<< "$LINE")
  MEAN=$(sed -n 's/.*doubles ring \([0-9.]*\) px apart on average.*/\1/p' <<< "$LINE")
  MAX=$(sed -n 's/.* and \([0-9.]*\) px at most.*/\1/p' <<< "$LINE")
  M=$(sed -n 's/.*match \([0-9.-]*\) against.*/\1/p' <<< "$LINE")
  S=$(sed -n 's/.*, in \([0-9.]*\) s;.*/\1/p' <<< "$LINE")
  SB=$(sealed_bull held "$c")
  WANT="$(awk -F, '{ printf "%.1f,%.1f", $1, $2 }' <<< "$SB")"
  if [ "$N" = 1 ] && [ -n "$SB" ] && [ "$CB" = "$WANT" ] &&
     awk -v a="${APART:-99}" -v m="${MEAN:-99}" -v s="${M:-0}" 'BEGIN { exit !(a <= 6 && m <= 20 && s >= 0.8) }'; then
    say "OK   checked camera $c: bull $APART px apart (colour $CB, sealed $SB), doubles ring $MEAN px on average and $MAX at most, match $M, fit in $S s" ok
  else
    say "FAIL checked camera $c: $N line(s); colour bull '$CB' against sealed '$WANT', bull ${APART:-none} px, ring ${MEAN:-none} px, match ${M:-none}" bad
  fi
done

echo
echo "=== off ======================================================================"
G=$(grep -a -c 'GREY CHECK' "$RUN/off.txt")
G1=$(grep -a -c 'GREY CHECK' "$RUN/stopped_off.txt")
if [ "$G" = 0 ] && [ "$G1" = 0 ]; then
  say "OK   off OD_GREY_CHECK=off says nothing about a check, on the whole clip and on one cycle" ok
else
  say "FAIL off OD_GREY_CHECK=off wrote $G and $G1 GREY CHECK line(s)" bad
fi

echo
echo "=== unchanged ================================================================"
if [ -n "$(sealed check)" ] && [ "$(sealed check)" = "$(sealed off)" ] && [ "$(sealed check)" = "$(sealed held)" ]; then
  say "OK   unchanged the check, off and held runs seal the same geometry" ok
else
  say "FAIL unchanged the seals differ: check '$(sealed check)' off '$(sealed off)' held '$(sealed held)'" bad
fi
NS=$(scores check | wc -l)
if [ "$NS" -gt 0 ] && [ "$(scores check)" = "$(scores off)" ]; then
  say "OK   unchanged both runs publish the same $NS SCORE lines" ok
else
  say "FAIL unchanged the SCORE lines differ: $NS with the check, $(scores off | wc -l) without" bad
  diff <(scores off) <(scores check) | head -20
fi

echo
echo "=== stopped =================================================================="
STOP=$(grep -a 'GREY CHECK: the board stopped before camera(s)' "$RUN/stopped.txt")
DONE=$(grep -a -c 'GREY CHECK: camera [0-9]*, calibrated by colour, checked' "$RUN/stopped.txt")
LATE=$(awk -v a="$(cat "$RUN/stopped.wall")" -v b="$(cat "$RUN/stopped_off.wall")" 'BEGIN { printf "%.1f", a - b }')
if [ -n "$STOP" ] && [ "$(cat "$RUN/stopped.rc")" = 0 ] &&
   awk -v l="$LATE" 'BEGIN { exit !(l <= 15) }'; then
  say "OK   stopped after one cycle, $DONE camera(s) checked and the rest said: '$(sed 's/.*GREY CHECK: //' <<< "$STOP")'; rc 0, $LATE s longer than under the pin" ok
else
  say "FAIL stopped: stop line $([ -n "$STOP" ] && echo present || echo absent), rc $(cat "$RUN/stopped.rc"), $LATE s longer than under the pin" bad
fi

echo
echo "=== measured ================================================================="
echo "whole clip: wall $(cat "$RUN/check.wall") s with the check, $(cat "$RUN/off.wall") s under the pin;" \
  "median Processing $(median_ms check) ms with, $(median_ms off) ms without"
echo "held:       wall $(cat "$RUN/held.wall") s with the check"
echo "one cycle:  wall $(cat "$RUN/stopped.wall") s with the check, $(cat "$RUN/stopped_off.wall") s under the pin"

echo
if [ "$FAIL" = 0 ]; then
  echo "I2094 PASS"
else
  echo "I2094 FAIL ($FAIL)"
fi
exit $FAIL
