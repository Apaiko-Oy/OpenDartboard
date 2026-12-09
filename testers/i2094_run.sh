#!/bin/bash
# turnaus#2094's harness: every camera the colour method calibrates is fitted again by the
# black-and-white fit after the seal, in the background, and one GREY CHECK line says how far
# apart the two place the bull and the doubles ring, and what the fit matched.
#
#   testers/run_all.sh 2094-greycheck   build the tree and run this
#   testers/i2094_run.sh                run it against this checkout's src/ and build/
#
# testers/i2094_inside.sh holds what is measured and asserted: build/opendartboard on
# rig-20260918, the whole clip with the check and with OD_GREY_CHECK=off, and a start that
# stops after one cycle, while the check is still fitting.
#
# The script ends on `exit`, never on an `echo`: #1463, #1479.
set -u
. "$(dirname "${BASH_SOURCE[0]}")/tester_paths.sh"

RUN="$OD_RUNS_BASE/2094"
if [ -d "$RUN" ]; then
  od_run "2094-clean" --network none -v "$OD_RUNS_BASE":/base "$OD_IMAGE" \
    rm -rf /base/2094 > /dev/null 2>&1
fi
rm -rf "$RUN" 2> /dev/null
mkdir -p "$RUN"

# CRLF-safe copy, i1551_run.sh's reason.
tr -d '\r' < "$OD_TREE_ROOT/testers/i2094_inside.sh" > "$RUN/inside.sh"

T0=$(date +%s)
od_run "2094" --cpus=2 --network none -e HOME=/root \
  -v "$OD_TREE_ROOT":/app:ro -v "$RUN":/run2094 -w /run2094 \
  "$OD_IMAGE" bash /run2094/inside.sh 2>&1 | tee "$RUN/out.txt"
RC=${PIPESTATUS[0]}

echo "RUN=2094 rc=$RC wall_s=$(( $(date +%s) - T0 )) load_at_end=$(cut -d' ' -f1 /proc/loadavg) dir=$RUN"
exit $RC
