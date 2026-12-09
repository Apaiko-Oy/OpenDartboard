#!/bin/bash
# turnaus#2096: the board sends why each camera failed to calibrate, and how its start went.
#
# Two halves, i1882_check.sh's shape:
#
#   PURE   testers/i2096_reason_check.cpp over calibration_reason.hpp, beat_body.hpp,
#          start_report.hpp and board_sight.hpp: the census of every recordCameraFault call
#          in geometry_calibration.cpp, board_look's sentences, the exact beat bytes, the
#          ULID. Run twice -- the second time under OD_LOOK=frame for the one sentence only
#          that switch can produce. Then six MUTATED SCRATCH COPIES of src
#          (testers/i2096_mutations.py holds them and each one's prediction), each red on
#          exactly the named labels.
#   WIRE   testers/phases2096/2096-start.sh: build/opendartboard against turnaus_stub.py, four
#          starts -- cameras that do not open (NOT_ATTEMPTED), the shipped mocks (MEASURED),
#          the same with --reuse-calibration (REUSED) and a start answering a recalibration
#          request (startRequest) -- every beat read as it arrived.
#
# The script ends on `exit`, never on an `echo`: #1463, #1479.
set -u
. "$(dirname "${BASH_SOURCE[0]}")/tester_paths.sh"
echo "################ PURE ################"
od_run "2096-pure" --network none \
  -v "$OD_TREE_ROOT":/app:ro -w /app "$OD_IMAGE" bash -c '
  set -u
  GC=src/detector/geometry/calibration/geometry_calibration.cpp
  compile() { # $1 root holding src, $2 output
    g++ -std=c++17 -O1 -Wall -Wextra -I "$1/src" -I "$1/src/utils" -o "$2" testers/i2096_reason_check.cpp
  }
  runs() { # $1 binary, $2 root holding src
    env -u OD_LOOK "$1" "$2/$GC" < /dev/null && env OD_LOOK=frame "$1" "$2/$GC" < /dev/null
  }
  compile /app /tmp/b_tree || { echo "COMPILE_FAILED"; exit 2; }
  echo "==== the tree ==================================================================="
  runs /tmp/b_tree /app
  [ $? -eq 0 ] || { echo "FAIL the tree did not hold"; exit 1; }
  BAD=0
  while read -r name total labels; do
    echo "==== mutation $name =========================================================="
    echo "PREDICTION: fails, with exactly $total FAIL line(s): $labels"
    rm -rf "/tmp/$name"; mkdir -p "/tmp/$name"; cp -r src "/tmp/$name/src"
    python3 testers/i2096_mutations.py apply "$name" "/tmp/$name" || { echo "FAIL mutation $name did not land"; BAD=1; continue; }
    compile "/tmp/$name" "/tmp/b_$name" || { echo "COMPILE_FAILED ($name)"; BAD=1; continue; }
    runs "/tmp/b_$name" "/tmp/$name" > "/tmp/$name.out" 2>&1
    rc=$?
    cat "/tmp/$name.out"
    # "^FAIL " with the space: FAILURES: n would match "^FAIL" (#1556).
    fails=$(grep -c "^FAIL " "/tmp/$name.out")
    ok=1
    for want in $labels; do
      label=${want%%=*}; n=${want##*=}
      got=$(grep -c "^FAIL $label" "/tmp/$name.out")
      echo "mutation $name label $label predicted=$n got=$got"
      [ "$got" -eq "$n" ] || ok=0
    done
    echo "mutation $name rc=$rc fails=$fails"
    if [ $rc -ne 0 ] && [ "$fails" -eq "$total" ] && [ $ok -eq 1 ]; then :; else
      echo "FAIL mutation $name did not fail as predicted"; BAD=1; fi
  done < <(python3 testers/i2096_mutations.py list)
  [ $BAD -eq 0 ] || exit 1
  echo "PURE: THE TREE AND ALL SIX MUTATIONS HELD"
  exit 0
'
PURE=$?
echo "PURE_RC=$PURE"
if [ "${OD_2096_PURE_ONLY:-0}" = "1" ]; then
  exit $PURE
fi
echo "################ WIRE ################"
BASE="$OD_RUNS_BASE/2096"
RUN="$BASE/wire"
mkdir -p "$BASE"
if [ -d "$RUN" ]; then
  od_run "2096-clean" --network none -v "$BASE":/base "$OD_IMAGE" rm -rf /base/wire > /dev/null 2>&1
fi
rm -rf "$RUN" 2> /dev/null
mkdir -p "$RUN/cfg"
cp "$OD_TREE_ROOT/testers/phases2096/2096-start.sh" "$RUN/inside.sh"
T0=$(date +%s)
od_run "2096-wire" --cpus=2 --network none -e HOME=/root \
  -v "$OD_TREE_ROOT":/app:ro \
  -v "$RUN":/run2096 -v "$RUN/cfg":/root/.config \
  -w /run2096 "$OD_IMAGE" bash /run2096/inside.sh
WIRE=$?
echo "WIRE_RC=$WIRE wall_s=$(( $(date +%s) - T0 )) load_at_end=$(cut -d' ' -f1 /proc/loadavg) dir=$RUN"
[ $PURE -eq 0 ] && [ $WIRE -eq 0 ]
exit $?
