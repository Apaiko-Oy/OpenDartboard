#!/bin/bash
# turnaus#2092: a board waits for its cameras to settle before it calibrates, held pure on
# synthetic pictures and a synthetic clock. One compile of the tree plus six of a MUTATED
# SCRATCH COPY of camera_settle.hpp, i1904_check.sh's shape and for its reason: the tree is
# mounted read-only and never written; each mutation is a replacement in a copy under the
# container's /tmp, and its needle must occur exactly once before and not at all after.
#
#   1. the tree           i2092_settle_check -- must pass whole
#   2. no wait            the wait reads nothing, the board before #2092 -- PREDICTION:
#                         exactly 20 FAILs, steady: 2, ramp: 2, colour: 1, mixed: 2,
#                         limit: 2, dark: 2, saturated: 8, cast: 1
#   3. band ignored       a camera settles on its first full window whatever it did in it --
#                         PREDICTION: exactly 8 FAILs, ramp: 2, colour: 1, mixed: 1, limit: 2,
#                         saturated: 2
#   4. colour blind       only the green mean is watched, so white balance moving under a
#                         held brightness is not seen -- PREDICTION: exactly 1 FAIL, colour:
#   5. limit ignored      OD_SETTLE_MS is never reached -- PREDICTION: exactly 8 FAILs,
#                         limit: 3, dark: 2, zero: 1, saturated: 2
#   6. reuse waits        --reuse-calibration is not a reason not to wait -- PREDICTION:
#                         exactly 1 FAIL, skip:
#   7. spins              a cycle with no picture does not pause -- PREDICTION: exactly 1
#                         FAIL, dark:
#   8. saturation ignored turnaus#2099: a steady saturated picture settles, which is #2092's
#                         rule exactly -- PREDICTION: exactly 8 FAILs, saturated:
#   9. any colour         a picture is saturated when ANY colour's mean is at the top, not
#                         every one -- PREDICTION: exactly 1 FAIL, cast:
#
# Compiles only: no detector binary and no build/_deps.
# The script ends on `exit`, never on an `echo`: #1463, #1479.
set -u
. "$(dirname "${BASH_SOURCE[0]}")/tester_paths.sh"

od_run "2092-check" --network none \
  -v "$OD_TREE_ROOT":/app:ro -w /app "$OD_IMAGE" bash -c '
  set -u
  HDR=src/utils/camera_settle.hpp
  compile() { # $1 include root for src, $2 output
    g++ -std=c++17 -O1 -Wall -Wextra -I "$1" -I "$1/utils" \
        -o "$2" testers/i2092_settle_check.cpp $(pkg-config --cflags --libs opencv4)
  }
  mutate() { # $1 scratch dir, $2 header, $3 needle (exactly once), $4 replacement
    rm -rf "$1"; mkdir -p "$1"; cp -r src "$1/src"
    python3 - "$1/$2" "$3" "$4" <<PY
import sys
p, a, b = sys.argv[1:4]
s = open(p).read()
before = s.count(a)
s = s.replace(a, b)
after = s.count(a)
open(p, "w").write(s)
print("mutation in %s: needle found %d time(s) before, %d after" % (p, before, after))
sys.exit(0 if (before == 1 and after == 0) else 1)
PY
  }
  run_mutation() { # $1 name, $2 header, $3 needle, $4 replacement, $5 total FAILs, $6.. label:count
    local name=$1 hdr=$2 needle=$3 repl=$4 total=$5; shift 5
    echo "==== mutation $name =========================================================="
    echo "PREDICTION: fails, with exactly $total FAIL line(s): $*"
    mutate "/tmp/$name" "$hdr" "$needle" "$repl" || { echo "FAIL mutation $name did not land"; return 1; }
    compile "/tmp/$name/src" "/tmp/b_$name" || { echo "COMPILE_FAILED ($name)"; return 1; }
    env -u OD_SETTLE_MS timeout 60 "/tmp/b_$name" < /dev/null > "/tmp/$name.out" 2>&1
    local rc=$? fails ok=1
    cat "/tmp/$name.out"
    # "^FAIL " with the space: FAILURES: n would match "^FAIL" (#1556).
    fails=$(grep -c "^FAIL " "/tmp/$name.out")
    for want in "$@"; do
      local label=${want%%=*} n=${want##*=} got
      got=$(grep -c "^FAIL $label" "/tmp/$name.out")
      echo "mutation $name label $label predicted=$n got=$got"
      [ "$got" -eq "$n" ] || ok=0
    done
    echo "mutation $name rc=$rc fails=$fails"
    [ $rc -ne 0 ] && [ "$fails" -eq "$total" ] && [ $ok -eq 1 ] ||
      { echo "FAIL mutation $name did not fail as predicted"; return 1; }
  }

  compile src /tmp/b_tree || { echo "COMPILE_FAILED"; exit 2; }
  echo "==== 1. the tree ============================================================="
  env -u OD_SETTLE_MS timeout 60 /tmp/b_tree < /dev/null
  [ $? -eq 0 ] || { echo "FAIL the tree did not hold"; exit 1; }

  BAD=0
  run_mutation no_wait "$HDR" \
    "if (everyone || now - began >= limit_ms)" \
    "if (true)" \
    20 "steady:=2" "ramp:=2" "colour:=1" "mixed:=2" "limit:=2" "dark:=2" "saturated:=8" "cast:=1" || BAD=1
  run_mutation band_ignored "$HDR" \
    "spread() <= kSteadyBand" \
    "true" \
    8 "ramp:=2" "colour:=1" "mixed:=1" "limit:=2" "saturated:=2" || BAD=1
  run_mutation colour_blind "$HDR" \
    "return std::max({hi[0] - lo[0], hi[1] - lo[1], hi[2] - lo[2]});" \
    "return hi[1] - lo[1];" \
    1 "colour:=1" || BAD=1
  run_mutation limit_ignored "$HDR" \
    "if (everyone || now - began >= limit_ms)" \
    "if (everyone)" \
    8 "limit:=3" "dark:=2" "zero:=1" "saturated:=2" || BAD=1
  run_mutation reuse_waits "$HDR" \
    "        if (reusing)" \
    "        if (false)" \
    1 "skip:=1" || BAD=1
  run_mutation spins "$HDR" \
    "if (!any && pause)" \
    "if (false)" \
    1 "dark:=1" || BAD=1
  run_mutation saturation_ignored "$HDR" \
    "if (saturated(last_.back()))" \
    "if (false)" \
    8 "saturated:=8" || BAD=1
  run_mutation any_colour "$HDR" \
    "(m.b >= kSaturatedHigh && m.g >= kSaturatedHigh && m.r >= kSaturatedHigh)" \
    "(m.b >= kSaturatedHigh || m.g >= kSaturatedHigh || m.r >= kSaturatedHigh)" \
    1 "cast:=1" || BAD=1
  [ $BAD -eq 0 ] || exit 1
  echo "ALL NINE HELD"
  exit 0
'
exit $?
