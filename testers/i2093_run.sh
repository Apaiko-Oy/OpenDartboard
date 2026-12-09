#!/bin/bash
# turnaus#2093: a camera the colour method refuses is calibrated by the black-and-white fit,
# on the club's start-up stills (testers/fixtures2003/) and the trial's Winmau stills
# (testers/fixtures2093/) under lights the colour method refuses. i2093_inside.sh holds
# what is asserted. It compiles the calibration from the tree's
# source and measures no detector binary, so OD_SKIP_BUILD changes nothing about it.
#
#   testers/i2093_run.sh              this tree
#   testers/i2093_run.sh <tree-root>  the same pictures and the same assertions against
#                                     another tree's src/ -- the mutation proof's control
set -u
. "$(dirname "${BASH_SOURCE[0]}")/tester_paths.sh"

RUN="$OD_RUNS_BASE/2093"
docker rm -f "$(od_name i2093)" > /dev/null 2>&1
rm -rf "$RUN" 2>/dev/null
mkdir -p "$RUN"

MOUNT=()
INSIDE_SRC=/app
if [ -n "${1:-}" ]; then
  MOUNT=(-v "$(cd "$1" && pwd)":/other:ro)
  INSIDE_SRC=/other
fi

START=$(date +%s)
od_run "i2093" --cpus=2 --network none -v "$OD_TREE_ROOT":/app:ro "${MOUNT[@]}" -v "$RUN":/run2093 \
  "$OD_IMAGE" bash /app/testers/i2093_inside.sh "$INSIDE_SRC" 2>&1 | tee "$RUN/out.txt"
RC=${PIPESTATUS[0]}
END=$(date +%s)

echo "RUN=2093 rc=$RC seconds=$((END - START)) load_at_end=$(cut -d' ' -f1 /proc/loadavg)"
exit $RC
