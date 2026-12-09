#!/bin/bash
# turnaus#2093, inside the container: the club's start-up stills (testers/fixtures2003/, the
# Harrows of 2026-11-17) and the trial's six Winmau stills (testers/fixtures2093/), under
# the trial's lights, read by calibrateSingleCamera through i2093_still_check.cpp. One
# compile, the same binary run two ways:
#
#   unset            the tree's rule: a camera the colour method refuses is tried with the
#                    black-and-white fit, and is the fit's at a match of 0.80 or more
#   OD_GREY_FIT=off  no backup: the detector before #2093. It is the CONTROL, and it must
#                    stay red: a lit picture the colour method calibrates proves nothing
#
#   i2093_inside.sh [tree-root]     default /app; the mutation proof hands it a copy of the
#                                   tree with the fit taken out
#
# What is asserted, by label:
#
#   pictures   the nine stills are there
#   control    under the pin, warm, very warm and colourless light refuse the colour
#              method on every one of the 27 (picture, light) pairs
#   rescued    unset, every one of the 27 calibrates, by the fit (the log says so, with its
#              match at or over the limit), with its bull within 6 px of the bull the colour
#              method finds on the same still as it is (Harrows camera 2: of its best live
#              looks, below), and the same wire bounding the 20
#   untouched  the nine stills as they are calibrate by colour, and unset reads them byte
#              for byte as the pin does: the fit is never run on a camera colour calibrates
#   noboard    a still with the board painted out and one scrambled into tiles (the trial's
#              hard.cpp, on harrows1 and winmau22_3) stay refused unset, and the log says the
#              fit was tried and what it matched, under the limit
#   reasons    turnaus#2096 at the join with #2093: each of the 27 rescued had a reason recorded
#              by its colour refusal, and ends with no calibrationFailures entry and no refusal
#              sentence held; each noboard picture, refused by both methods, carries the colour
#              method's reason, a named one (not OTHER)
set -u

SRC="${1:-/app}"
OUT=/run2093
FIX3=/app/testers/fixtures2003
FIX=/app/testers/fixtures2093
mkdir -p "$OUT"

FAILED=0
say() { echo "$1"; [ "$2" = ok ] || FAILED=1; }
field() { sed -n "s/.* $2=\([^ ]*\).*/\1/p" <<< "$1" | head -1; }

# name, picture, 0-based camera, bull for noboard, the bull a rescue is held to ("-": the one
# the colour method reads on the same still as it is). Harrows camera 2's still is the one
# whose colour bull is not the board's: (652,229) where its best live looks and the reading
# with the dark red set aside both put it at (646,228) (docs/rig.md, turnaus#2003).
STILLS=(
  "harrows1 $FIX3/camera_0_background.jpg 0 698,297"
  "harrows2 $FIX3/camera_1_background.jpg 1 0,0 646,228"
  "harrows3 $FIX3/camera_2_background.jpg 2 0,0"
  "winmau18_1 $FIX/winmau18_1.jpg 0 0,0"
  "winmau18_2 $FIX/winmau18_2.jpg 1 0,0"
  "winmau18_3 $FIX/winmau18_3.jpg 2 0,0"
  "winmau22_1 $FIX/winmau22_1.jpg 0 0,0"
  "winmau22_2 $FIX/winmau22_2.jpg 1 0,0"
  "winmau22_3 $FIX/winmau22_3.jpg 2 698,284"
)
REFUSING="warm verywarm nocolour"

echo "=== building the still check against $SRC ===================================="
if ! g++ -std=c++17 -O2 -I "$SRC/src" -I "$SRC/src/utils" -I "$SRC/src/detector/geometry/calibration" \
    -o "$OUT/check" /app/testers/i2093_still_check.cpp \
    "$SRC"/src/detector/geometry/calibration/*.cpp \
    "$SRC"/src/detector/geometry/detection/score_processing.cpp \
    "$SRC"/src/detector/geometry/detection/dart_processing.cpp \
    "$SRC"/src/detector/geometry/detection/motion_processing.cpp \
    $(pkg-config --cflags --libs opencv4) -lpthread > "$OUT/check.build.log" 2>&1; then
  tail -30 "$OUT/check.build.log"
  echo "FAIL the still check did not build; nothing below measures anything"
  exit 2
fi

# $1 rule (unset|off), $2 name, $3 picture, $4 camera, $5 light, $6 bull
read_one() {
  local log="$OUT/$1_$2_$5.log"
  mkdir -p "$OUT/wd" && cd "$OUT/wd" || return 2
  if [ "$1" = off ]; then
    OD_GREY_FIT=off "$OUT/check" "$3" "$4" "$5" "$6" 2>&1 | sed 's/\x1b\[[0-9;]*m//g' > "$log"
  else
    env -u OD_GREY_FIT "$OUT/check" "$3" "$4" "$5" "$6" 2>&1 | sed 's/\x1b\[[0-9;]*m//g' > "$log"
  fi
  local rc=${PIPESTATUS[0]}
  cd / || return 2
  return $rc
}
row() { grep -a "^I2093 " "$OUT/$1_$2_$3.log" | head -1; }
rescue_line() { grep -a "calibrated by the black-and-white fit, the colour method having refused it" "$OUT/$1_$2_$3.log" | head -1; }
match_of() { sed -n 's/.*match \([0-9.-]*\) against.*/\1/p' <<< "$1" | head -1; }

echo
echo "=== pictures ================================================================="
for s in "${STILLS[@]}"; do
  set -- $s
  if [ -s "$2" ]; then
    say "OK   pictures $1 is there ($(stat -c %s "$2") bytes)" ok
  else
    say "FAIL pictures $1 is missing: $2" bad
  fi
done

for s in "${STILLS[@]}"; do
  set -- $s
  for light in asis $REFUSING; do
    for rule in off unset; do
      read_one "$rule" "$1" "$2" "$3" "$light" "$4" || say "FAIL the check exited non-zero: $rule $1 $light; see $OUT/${rule}_$1_$light.log" bad
    done
    echo "$1 $light: off sees=$(field "$(row off "$1" "$light")" sees), unset sees=$(field "$(row unset "$1" "$light")" sees) $(match_of "$(grep -a 'black-and-white fit' "$OUT/unset_$1_$light.log" | head -1)")"
  done
done

echo
echo "=== untouched: the stills as they are ========================================"
for s in "${STILLS[@]}"; do
  set -- $s
  OFF=$(row off "$1" asis); UNSET=$(row unset "$1" asis)
  FITLINES=$(grep -a -c "black-and-white fit" "$OUT/unset_$1_asis.log")
  if [ "$(field "$OFF" sees)" = 1 ] && [ "$OFF" = "$UNSET" ] && [ "$FITLINES" = 0 ]; then
    say "OK   untouched $1 calibrates by colour, and unset is the pin's row byte for byte with no fit run: bull $(field "$UNSET" bull), R=$(field "$UNSET" R), wedge20=$(field "$UNSET" wedge20)" ok
  else
    say "FAIL untouched $1: off sees=$(field "$OFF" sees), rows equal=$([ "$OFF" = "$UNSET" ] && echo yes || echo no), fit lines unset=$FITLINES" bad
  fi
done

echo
echo "=== control: OD_GREY_FIT=off, the detector before #2093 ======================="
REFUSED=0
for s in "${STILLS[@]}"; do
  set -- $s
  for light in $REFUSING; do
    if [ "$(field "$(row off "$1" "$light")" sees)" = 0 ] && [ "$(grep -a -c 'black-and-white fit' "$OUT/off_$1_$light.log")" = 0 ]; then
      REFUSED=$((REFUSED + 1))
    else
      echo "     control $1 $light calibrates by colour under the pin, or ran the fit"
    fi
  done
done
if [ "$REFUSED" = 27 ]; then
  say "OK   control the colour method refuses all 27 (picture, light) pairs under the pin, and no fit is run" ok
else
  say "FAIL control the colour method refuses $REFUSED of 27 under the pin, so those lights no longer hold the fault" bad
fi

echo
echo "=== rescued: unset ============================================================"
RESCUED=0
for s in "${STILLS[@]}"; do
  set -- $s
  REF=$(row off "$1" asis)
  RB=$(field "$REF" bull); RW=$(field "$REF" wedge20)
  [ -n "${5:-}" ] && RB="($5)"
  RX=$(sed -n 's/^(\([0-9-]*\),.*/\1/p' <<< "$RB"); RY=$(sed -n 's/^([0-9-]*,\([0-9-]*\))$/\1/p' <<< "$RB")
  for light in $REFUSING; do
    R=$(row unset "$1" "$light")
    LINE=$(rescue_line unset "$1" "$light")
    M=$(match_of "$LINE")
    B=$(field "$R" bull)
    BX=$(sed -n 's/^(\([0-9-]*\),.*/\1/p' <<< "$B"); BY=$(sed -n 's/^([0-9-]*,\([0-9-]*\))$/\1/p' <<< "$B")
    if [ "$(field "$R" sees)" = 1 ] && [ -n "$LINE" ] && awk -v m="${M:-0}" 'BEGIN { exit !(m + 0 >= 0.8) }' &&
       awk -v x="${BX:-0}" -v y="${BY:-0}" -v rx="${RX:-0}" -v ry="${RY:-0}" 'BEGIN { dx = x - rx; dy = y - ry; exit !(dx * dx + dy * dy <= 36) }' &&
       [ "$(field "$R" wedge20)" = "$RW" ] && [ "$(field "$R" geometryAccepted)" = 1 ]; then
      RESCUED=$((RESCUED + 1))
      echo "     rescued $1 $light: match $M, bull $B (held to $RB), wedge20=$(field "$R" wedge20), doubles $(field "$R" doubles)"
    else
      say "FAIL rescued $1 $light: sees=$(field "$R" sees) match=${M:-none} bull $B against colour's $RB, wedge20=$(field "$R" wedge20) against $RW, geometryAccepted=$(field "$R" geometryAccepted)" bad
    fi
  done
done
if [ "$RESCUED" = 27 ]; then
  say "OK   rescued all 27 calibrate by the black-and-white fit, each within 6 px of the reference bull and on colour's wedge 20" ok
else
  say "FAIL rescued $RESCUED of 27" bad
fi

echo
echo "=== noboard: no board, and a scrambled picture ================================"
for s in "${STILLS[@]}"; do
  set -- $s
  [ "$4" = 0,0 ] && continue
  for light in noboard scrambled; do
    read_one unset "$1" "$2" "$3" "$light" "$4" || say "FAIL the check exited non-zero: unset $1 $light" bad
    R=$(row unset "$1" "$light")
    LINE=$(grep -a "was tried with the black-and-white fit and stays refused" "$OUT/unset_$1_$light.log" | head -1)
    M=$(match_of "$LINE")
    if [ "$(field "$R" sees)" = 0 ] && [ -n "$LINE" ] && awk -v m="${M:-1}" 'BEGIN { exit !(m + 0 < 0.8) }'; then
      say "OK   noboard $1 $light stays refused; the fit was tried and matched $M" ok
    else
      say "FAIL noboard $1 $light: sees=$(field "$R" sees), fit line $([ -n "$LINE" ] && echo present || echo absent), match ${M:-none}" bad
    fi
  done
done

echo
echo "=== reasons: what the heartbeat would say (turnaus#2096) ======================"
CLEARED=0
for s in "${STILLS[@]}"; do
  set -- $s
  for light in $REFUSING; do
    R=$(row unset "$1" "$light")
    if [ "$(field "$R" colourReason)" != none ] && [ -n "$(field "$R" colourReason)" ] &&
       [ "$(field "$R" reason)" = none ] && [ "$(field "$R" recorded)" = 0 ]; then
      CLEARED=$((CLEARED + 1))
    else
      say "FAIL reasons $1 $light rescued: colour said $(field "$R" colourReason), heartbeat reason $(field "$R" reason), sentence held $(field "$R" recorded)" bad
    fi
  done
done
if [ "$CLEARED" = 27 ]; then
  say "OK   reasons all 27 rescued had a colour reason recorded and end with no calibrationFailures entry and no sentence held" ok
else
  say "FAIL reasons $CLEARED of 27 rescued end with no calibrationFailures entry" bad
fi
for s in "${STILLS[@]}"; do
  set -- $s
  [ "$4" = 0,0 ] && continue
  for light in noboard scrambled; do
    R=$(row unset "$1" "$light")
    C=$(field "$R" colourReason)
    if [ "$(field "$R" reason)" = "$C" ] && [ -n "$C" ] && [ "$C" != none ] && [ "$C" != OTHER ]; then
      say "OK   reasons $1 $light refused by both methods goes out as the colour method's $C" ok
    else
      say "FAIL reasons $1 $light refused by both: heartbeat reason $(field "$R" reason), colour said ${C:-nothing}" bad
    fi
  done
done

echo
if [ "$FAILED" = 0 ]; then
  echo "I2093 PASS"
else
  echo "I2093 FAIL"
fi
exit $FAILED
