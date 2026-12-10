#!/bin/bash
# #1335: one command runs every tester in this repository and says which failed.
#
# Six slices merged on 2026-09-18, each gated only against the tree its own agent held,
# and nothing ran the whole of testers/ on the merged result -- there was no way to. Every
# harness named the worktree it was written in, so running a sibling's tester meant copying
# it to scratch and repointing it by hand, and three agents each did that separately while
# two testers sat red on main. This is the command a merge can be gated on.
#
#   testers/run_all.sh                    build, then every tester
#   testers/run_all.sh 1320 1317          only the testers whose label contains one of these
#   OD_SKIP_BUILD=1 testers/run_all.sh    measure the binary already in build/
#   OD_TESTER_TIMEOUT=1800 …              seconds one tester may take (default 1200), and
#                                         it governs every tester, `slow` ones included
#
# It builds first, and that is not convenience. Every detector tester measures
# build/opendartboard, and the numbers several of them assert belong to the DEV build:
# DEBUG_SEEK_VIDEO seeks a file source three seconds in, so a release binary calibrates on
# a different frame of the same clip and measures a different bull, a different wire count
# and a different camera census. #1319's agent measured both of this issue's "failures" on
# a release build of the same commit this passes on. A gate that does not build the thing
# it measures is gating on whatever was left in the tree.
#
# One tester at a time, deliberately: they run the detector under --cpus=2 with real
# footage and three of them race a clock, so two at once measure each other's load.
set -u
. "$(dirname "${BASH_SOURCE[0]}")/tester_paths.sh"

T="$OD_TREE_ROOT/testers"
LOGS="$OD_RUNS_BASE/run_all"
TIMEOUT="${OD_TESTER_TIMEOUT:-1200}"

if ! command -v docker > /dev/null; then
  echo "run_all: docker is not on this machine, and every tester but one runs in $OD_IMAGE" >&2
  exit 2
fi
if ! docker image inspect "$OD_IMAGE" > /dev/null 2>&1; then
  echo "run_all: the image $OD_IMAGE is not on this machine; build it with 'docker compose build opendartboard'" >&2
  exit 2
fi

# ---- the testers, in the order a reader would want to see them fail --------------------
# label                       what runs it. Labels are matched as substrings by the
# arguments, so 'run_all.sh 1317' runs both of #1317's.
LABELS=(); CMDS=(); LIMITS=()
tester() { LABELS+=("$1"); LIMITS+=("$TIMEOUT"); shift; CMDS+=("$*"); }

# A tester whose honest cost is more than the default, with the measured number beside it
# (#1341). Before this, 1317-asan -- the memory-safety check, and the most expensive thing
# in this file -- was given the same 1200 s as a tester that runs the detector for forty
# seconds, and on a loaded box it reported `no answer in 1200s`, which is not a finding and
# reads exactly like one. Write the measurement into the comment beside the call: a number
# nobody measured is how the 1200 itself got here. OD_TESTER_TIMEOUT still wins where it is
# set, so a run that wants everything to fail fast still can.
slow() { [ -n "${OD_TESTER_TIMEOUT:-}" ] || LIMITS[$(( ${#LABELS[@]} - 1 ))]="$1"; }

tester address            "bash '$T/check_default_address.sh'"

# #1452: and this one is about release.yml rather than about the detector, so it costs no
# container and no build either. It asks whether a pull request can still reach the Windows
# job and still publish nothing when it does -- both of which can stop being true with no
# diff to the trigger, because GitHub skips a job whose `needs` was skipped and says so in
# grey. It compiles nothing and reads no C++: #1452 rejected a lint for nonstandard
# identifiers on the grounds that a check which looks like a Windows build and is not one
# is worse than none, and this is not that check.
# #1607: its python runs INSIDE $OD_IMAGE (the tree at /app, read-only, --network none),
# because the box that runs the suite has no host python3 and this row read rc=49 there --
# #1560's rule, written beside 1560-lensmodel below. So it costs one container start now.
tester 1452-pr-build      "bash '$T/i1452_pr_build_check.sh'"
# #1787: the board's full per-dart account in the Turnaus body, the log upload's offset
# bookkeeping, and the ring of kept frames a corrected dart's pictures are served from.
# Three pure checks compiled in one container (the body check links turnaus_client.cpp;
# the frames check links nothing and measures the bytes per kept dart on a real
# rig-20260918 frame), each with its mutation inside and the prediction stated first:
# a body with `path` erased is named by field, a chunk re-posted at a stale offset moves
# nothing, and the frames buffer answers "gone" for dart N-10 after N darts. No detector
# binary; OD_SKIP_BUILD changes nothing about it. MEASURED 2026-10-10 on the 4-core box,
# to completion, rc=0: 204 s wall with another checkout's replay container alongside --
# nearly all of it the three -O1 compiles of turnaus_client.cpp; the assertions run in
# milliseconds. No `slow`: well inside the default 1200. Re-measured ALONE 2026-10-11 on
# the same box (#1828, after the loop came to name its three sources whole so census.sh
# sees the upload and frames checks reached): 116 s wall, rc=0.
tester 1787-account       "bash '$T/i1787_check.sh'"
# turnaus#1912: darts never wait behind an END's log and frames uploads. The scheduling
# rule's pure check on src/communication/duty_gate.hpp with two mutations (#1787's inline
# duties: the dart waits behind the upload; a gate never asked: the upload resumes over a
# dart in flight), then the real TurnausClient against testers/i1912_stub.py -- the END's
# log and frames still arrive, a dart offered 2 s into a 10 s frames upload is answered
# under 1 s, the push posts share one kept connection, a 503 and its retry are said at
# INFO -- and the same harness on ace2ade's src/ as the control, predicted red (it read
# 7984 ms and 4 posts on 4 connections). No detector binary; OD_SKIP_BUILD changes nothing
# beyond build/_deps. MEASURED 2026-10-20 on the 4-core box at load ~5, rc=0: 121 s wall,
# nearly all of it the two -O1 compiles of turnaus_client.cpp and the two 10 s holds.
tester 1912-push-lane     "bash '$T/i1912_check.sh'"
# turnaus#1789: what #1787 posts and turnaus#1786 exports, read back here -- a session's
# truth line recounted into Turnaus's four counts per path, each corrected dart joined to
# its log window by reference, and its fault class named (#1781, #1707, #1782, #1766,
# #1773, #1628, #1556, #1820-#1822, a turn total naming no dart, or unclassified; #1819).
# The fixture is the 2026-10-10 session as the issues record it plus real rows and lines
# from the first two sessions read back (#1817, #1819); seven mutations with the prediction
# printed first: one `picked` moved (exactly the four counts it should), `degraded` struck
# from the columns line (refused, not miscounted), the takeout's END struck (exactly the two
# phantoms move), a real push and a real mention struck (#1817), the re-read's END struck
# and its Position moved 13 px (exactly the re-reads move, #1819). Stdlib python in
# $OD_IMAGE; no detector binary, so OD_SKIP_BUILD changes nothing about it. MEASURED
# 2026-10-11 on the 4-core box, rc=0: 8.4 s (4.4 s before #1819's two mutations). turnaus#1537
# adds the 24-column shape (`inferred` appended last) and three predicted mutations of it:
# 1.8 s on 2026-10-14 at load ~2, rc=0.
tester 1789-truth         "bash '$T/i1789_check.sh'"
# turnaus#1991: OD_KEEP_WINDOWS (window_keep.hpp) -- every published dart's window on disk,
# content-named and bounded oldest first -- and i1991_grade.py, a session's darts graded
# against its truth line. Two pure checks in one container with four mutations, each made
# on a copy and predicted first: pictures evicted before their account and a re-used
# picture not re-dated both turn `every account on disk has every picture it names` red by
# the picture's role; one replay read changed moves exactly exact/diffs/same/fixed; the
# grader made to grade every dart against what was published turns its self-test red on the
# corrected dart. The tree is mounted read-only; no detector binary, no build directory, no
# network: OD_SKIP_BUILD changes nothing about it. MEASURED 2026-11-14 on the 4-core box at
# load ~5, rc=0: 79 s wall (three -O1 compiles of the keep check; the python is under a
# second). No `slow`: well inside the default 1200.
tester 1991-windows       "bash '$T/i1991_check.sh'"
# turnaus#1991: the same switch on the real binary -- mocks/rig-20260918 pushed at the
# Turnaus stub with OD_KEEP_WINDOWS set, then unset (i1991_rig.py, on #1366's Stub and
# Board). Every dart the stub counted has an account whose pictures and calibration are on
# disk, no settled picture is its own reference, and a later dart's fresh reference is the
# previous kept dart's settled picture; unset writes nothing and prints no I1991 line. The
# two runs' sectors are printed and not compared (#1826). Windows pinned to cycles inside,
# on the board's own environment. MEASURED 2026-11-14 on the 4-core box at load ~3, rc=0:
# 527 s wall, two detector runs of 2000 cycles under --cpus=2 (20 darts, 20 accounts, 81
# pictures, 30,982,459 bytes: 1.55 MB a dart). No `slow`: inside the default 1200.
tester 1991-rig           "bash '$T/i1991_run.sh'"
# turnaus#1995: a kept window replays through the current binary. mocks/rig-20260918 pushed
# at the Turnaus stub once with OD_KEEP_WINDOWS set, the directory read again by
# `opendartboard --replay-windows` (dart_processing::closeKeptWindow, the seat; no camera, no
# stub), and every kept dart held to the body the stub counted for its reference: sector,
# path, cameras, and radius and angle to four places. A calibration stating another record
# size and a removed picture are each refused by name. Two predicted mutations, each an
# incremental rebuild of a COPY of the tree and its build inside the container (the checkout
# is mounted read-only): the working background not seated, and the stated record size not
# held to the struct. Needs build/ as well as the binary. Windows pinned to cycles inside.
# MEASURED 2026-11-14 on the 4-core box at load about 2, to completion, rc=0: 201 s wall under
# --cpus=2 (one rig run of 2000 cycles, 20 darts kept and 20 replayed as pushed, two
# rebuilds of one translation unit and a link each). No `slow`: inside the default 1200.
tester 1995-replay        "bash '$T/i1995_run.sh'"
# turnaus#1992: the wire-crossing census's arithmetic (i1992_crossing_census.py --synthetic:
# the residual's sign and split, the lens round trip, a planted homography and kappa
# fitted back, held-out wires predicted, the wire naming, a drawn band's edges read at half
# height bright or dim) and four predicted mutations of a scratch copy -- the radial sign,
# undistort a no-op, the naming one wire on, the edge at 0.3 of the height. Python in the
# image, no detector binary, no footage: the census's MEASUREMENT of the fixtures is an
# instrument (docs/rig.md) and is not run here. MEASURED 2026-11-14 on the 4-core box,
# alone at load about 2, to completion, rc=0: 14 s. No `slow`.
tester 1992-crossings     "bash '$T/i1992_check.sh'"
# turnaus#1992: OD_RING_CENSUS's reading (ring_census.hpp), pure -- a board drawn through a
# known map with the treble band 2 mm inward all round and the doubles band turned 3 mm
# with the angle, read back to 0.1 mm bright and at a third of the brightness; the parse
# and the default; the line's words; a black frame reading nothing. Then three predicted
# mutations of a scratch copy of the header: the edge at 0.3 of the height (5 labels), the
# residual's sign (3), unset reading on (2). Four compiles of one header against OpenCV,
# no detector binary. MEASURED 2026-11-14 on the 4-core box at load about 4, to
# completion, rc=0: 36 s. No `slow`.
tester 1992-ringline      "bash '$T/i1992_ring_check.sh'"
# turnaus#1997: OD_RING_REFIT (ring_refit.hpp, and where board_model.hpp applies it), pure --
# a board drawn through a known map and seen wrong the way #1992's census found the rig's
# cameras (doubles 2% large, the bull three pixels off): the refit carried on the calibration
# reads the four rings back to 0.3 mm and 48 true points to 0.4 mm through fitBoardToCamera,
# the comb keeps every wedge, `on` drops #1553's bloom adjustment and `bloom` keeps it, a
# calibration carrying none builds today's plane bit for bit, a black or a clipped frame
# keeps today's map by name, and the cache's refusal names both settings. Then four
# predicted mutations of a scratch copy of src/: the refit computed and not applied (4
# labels), a cache from the other setting accepted (1), unset reading on (2), any arc
# allowed missing (1). Five compiles with wire_model.cpp, no detector binary.
tester 1997-refit         "bash '$T/i1997_refit_check.sh'"

# The census first, because it is about this list itself and costs no container: a tester
# this file does not name is outside the gate, which is #1335's own shape one level down
# (#1371). Then the pure checks -- a compile and a few milliseconds each, so they are the
# cheapest place for a reader to learn the build is broken. MEASURED 2026-10-11 on the
# 4-core box at 390 programs, rc=0: 8.4 s wall at load 3.1, 9.6-10.2 s at load 5.2-5.5
# (#1829; it was 257 s before reachability became one indexed pass). No `slow`.
tester census            "bash '$T/census.sh'"
# Then the leak check, for the same reason and with the same cost: it starts containers but
# every one of them is `sleep`, and what it measures -- that a killed harness leaves nothing
# behind -- is a property of every tester below it (#1341).
# #1607: it stays on the HOST, because what it measures is the host's process groups and
# signals. Its victim launcher is no longer a host python3 (the box that runs the suite has
# none, so all six cases read "never came up"); it is `env --default-signal` and `setsid`,
# and a box without them is told so by name.
tester leaks              "bash '$T/leak_check.sh'"
tester 1346-vote          "bash '$T/unit_check.sh' 1346"
tester 1347-sector        "bash '$T/unit_check.sh' 1347"
tester 1349-background    "bash '$T/unit_check.sh' 1349"
tester 1350-vote-line     "bash '$T/unit_check.sh' 1350"
tester 1351-ledger        "bash '$T/unit_check.sh' 1351"
tester 1363-anchor        "bash '$T/unit_check.sh' 1363"
# #1451: `canScoreAPoint` -- the scorer's own guard, extracted so the startup census and
# `scorePoint` ask one expression -- plus the count and the per-camera naming built on it.
# It carries the ZERO board, which 1451-scoring deliberately does not: no cache this
# repository can write holds three refused rings, because the one shipped camera with a
# long ring produces it in one slot position only (measured; see the check's own header).
tester 1451-scorable      "bash '$T/unit_check.sh' 1451"

# #1477: the sentence --autocams prints about a camera it rejects. autocam::probe() is
# #ifdef _WIN32 and cannot be compiled here, so what this measures is the pure function
# outside that #ifdef which decides the verdict and writes the words -- the same two
# sentences capture.hpp prints at the OPEN site, held to each other so one cannot drift.
tester 1477-probe-format  "bash '$T/unit_check.sh' 1477"

# #1517: the no-consensus fallback and a camera whose ring set is incomplete. #1485
# zeroes a ring the band check refused, and a zeroed ellipse contains no point, so a
# camera whose treble ring was refused reads every treble as the single at the same
# radius -- and chooseScore took readings[0] BY INDEX, so a calibration failure on the
# lowest-index camera outranked a whole camera's treble on every dart, at the 0.7 of
# any lone reading. Rescued Codex design (wip-rescue-rings, 4bc3bd9), landed with the
# choice saying when the preference decided. Pure; costs one compile.
tester 1517-ringscomplete "bash '$T/unit_check.sh' 1517"

# The connected-bull regression: synthetic colour-stage boards asserting that a bull
# joined to the board's other markings by retained grey is recovered from its nested
# colour rings -- translated, scaled, rotated -- and that every near-miss (off-centre
# red, two candidates, a tiny speck, no red at all, an empty frame) still refuses. The
# maintainer's fix of 2026-09-22 (1e39e79) shipped it with a host-g++ driver and no row
# here, so the census met it unrun; registered by #1534. The driver keeps the hand-run
# image mode and says so in its own marker.
# MEASURED 2026-09-24 on the 4-core box, to completion, rc=0: wall 83 s on a QUIET box --
# Docker freshly restarted, zero other containers, one tester at a time, nothing else on
# the daemon -- so at this suite's measured 5.4x load factor a busy-box run is still
# ~450 s, well inside the default 1200. Nearly all of it is the one -O1 compile of the
# whole calibration directory; the assertions themselves run in milliseconds. No `slow`.
tester bull-colour        "bash '$T/unit_check.sh' bull-colour"

# #1510: the one-board fit against a PLANTED homography -- recovery within tolerance,
# and every rejection the issue names (no anchor, wrong ring identity, no held-out
# support, thin coverage, barrel distortion, no twenty-fold ring), each in its own words.
tester 1510-boardmodel    "bash '$T/unit_check.sh' 1510"
# #1510's fixture half, a PROBE (asserts nothing, fails only when it could not run):
# the fit's overlays and residuals on both rigs plus the upstream mocks as control.
# Registered by #1512 because it was NOT -- #1510 shipped i1510_inside.sh and no line
# here, so the label existed and the suite would never have run it (#1463,
# 1423-ringidentity's story retold, found by census.sh on the stacked gate). One
# build of the calibration stack and nine single-frame calibrations; no detector
# binary, so OD_SKIP_BUILD changes nothing about it.
tester 1510-fitcensus     "bash '$T/i1510_run.sh'"
# #1510 Phase 2: the model ANSWERS scoring questions, unwired. The pure check holds
# anchorOnBoard and scoreFromModel against the planted homography (both handednesses,
# the boundary distances #1512 will climb on); the census runs the real binary over
# both rig fixtures with OD_MODEL_SCORE=on -- one shadow line per camera per dart,
# existing verdict beside the model's beside the ground truth -- after a control run
# proving the guard's default prints nothing. Three whole-clip replays, i1499's cost.
tester 1510p2-modelcheck  "bash '$T/unit_check.sh' 1510p2"
tester 1510p2-census      "bash '$T/i1510p2_run.sh'"
# #1553: the treble band's scoring boundary, corrected per camera for the mask bloom
# the fit itself measures (the 91-line census above held 3 ring disagreements, all in
# the treble band, each inside its camera's own measured edge; a single global offset
# has an empty interval -- it must reach +3.1 mm for one camera's true T20 yet stay
# under +1.4 mm for another camera's agreeing S9). The pure check plants the bloom
# and holds the correction's application, its widen-only sign gate, its 8 mm bound,
# its no-measurement-no-correction denominators, and the required mutation with the
# prediction stated first. Costs one compile plus wire_model.cpp; the fixture half is
# 1510p2-census above, whose disagreement count this slice moves from 3 to 0.
tester 1553-bloomcheck    "bash '$T/unit_check.sh' 1553"
# #1511: the shaft-axis observation. The pure check builds every figure it judges --
# rotation, scale, fragmentation, a flight-dominated shape, shadows, two competing
# objects, near-end-on -- and measures the issue's required mutation on every run: each
# negative control is refused gated AND accepted with the gate off (AxisParams::gated,
# the same switch OD_AXIS_GATE=off throws in the pipeline), so the gates are proved
# load-bearing rather than decorative. Costs one compile, no extra translation units.
tester 1511-axischeck     "bash '$T/unit_check.sh' 1511"
# #1511's fixture half: the axis census on both rig fixtures against hand-measured
# shaft annotations (testers/i1511_annotations), plus the control run proving
# OD_SHAFT_CENSUS defaults off. Whole-clip replays, i1510p2's shape and cost.
tester 1511-axis          "bash '$T/i1511_run.sh'"
# #1554: the shaft's cast shadow is told from the shaft by intensity polarity against
# the reference the fresh diff was cut against, and subtracted from the axis support.
# The pure check builds figures whose LIGHTING is known -- the rig-22 known case's
# fused-shadow shape, a symmetric flight, a pure shadow band, a dark barrel on a dark
# wedge, a parallel competitor -- and measures the issue's required mutation on every
# run: disabling the subtraction (AxisParams::subtract_shadow, the same switch
# OD_AXIS_SHADOW=off throws in the pipeline) restores the displaced fit
# byte-for-byte. Costs one compile, no extra translation units.
tester 1554-shadowcheck   "bash '$T/unit_check.sh' 1554"
# #1554's fixture half: both rigs with the subtraction at its default and with the
# pin thrown, censused by the #1554-corrected matcher side by side; the pin census is
# exact (no off-arm line classified, no on-arm axis accepted unclassified) and the
# accuracy movement is reported, not asserted (run-to-run variance, i1511's rule).
# Four whole-clip replays, i1511's shape and cost.
tester 1554-shadow        "bash '$T/i1554_run.sh'"
# #1512: the entry intersection -- #1511's axes transported to the board plane per
# camera (l_board ~ H^T l_image), placed in one numbered frame by each camera's
# anchor, and solved as one weighted robust intersection, scored ONCE through
# scoreFromModel. The pure check holds every verdict against three planted cameras
# (one mirrored) and the issue's required mutations with predictions stated first:
# swapped correspondences, a 6% ring scaling, agreeing score strings that must move
# nothing. Costs one compile plus wire_model.cpp.
tester 1512-intersect     "bash '$T/unit_check.sh' 1512"
# #1678: when a camera under the scoring-area floor may corroborate another camera's
# advance (OD_LONE_CAMERA=on acts on it).
tester 1678-lonecheck     "bash '$T/unit_check.sh' 1678"
# #1681: each line's redundancy number in the entry solve, and the tip it asks for
# where the lines cannot check each other (OD_SOLVE_CONTROL=on acts on it).
tester 1681-control       "bash '$T/unit_check.sh' 1681"
# #1766: a two-line solve's across-wire sigma is its two lines' crossing angle (the rig's
# figure on that wedge, not the dart's), the live 1.08-sigma "clears" rebuilt on planted
# boards under crossingSigmas 1.0, the sentence that now says whose sigma it is, and the
# census over rig-20260929's two-line solves (one dev-window replay, OD_GEO_SCORE=on).
# Costs the pure check's compile plus one whole-clip replay: MEASURED 2026-10-10 on the
# 4-core box, alone after a bakeoff, 260 s at load 5.9.
tester 1766-twoline       "bash '$T/i1766_run.sh'"
# #1512's fixture half: the geometric census on both rigs against the ground-truth
# tables and i1511's annotations, side by side with what was published and with the
# string vote's own reading, plus the control proving OD_GEO_SCORE defaults off with
# published scores untouched and the #1505/#1535 falsification targets read out by name.
# #1584: each scorecard column is named for the line it reads -- `published` the SCORE
# line by the path I1555PUBLISH names, `string-vote` that line's vote= -- and a dart not
# published under the geometry-first rule the census is told of fails the row by name
# (I1512 PATH-MISMATCH). Four whole-clip replays, i1511's shape and cost.
tester 1512-entry         "bash '$T/i1512_run.sh'"
# #1555: WHICH of the two paths publishes. The decision is `decidePublishedPath`, pure and
# over primitives so score_processing.hpp need not reach entry_intersection.hpp (four pure
# checks link nothing, and 1451-scorable's two issues of COMPILE_FAILED are what a header
# dragging board_model/wire_model in costs). One compile, three runs of the same binary:
# the tree's rule, the OD_SCORE_PATH=vote pin restoring the pre-#1555 binary, and the
# mutation proof with its predicted failure count -- arithmetic on the census constant the
# check prints, stated before the run. Not a unit_check.sh row because the measurement is
# that TRIPLE on one binary (i1518_check.sh's and i1552_check.sh's reason).
tester 1555-publish       "bash '$T/i1555_check.sh'"
# #1555's fixture half: both paths over every ground-truthed fixture in BOTH calibration
# windows (#1551 -- the registry build's 3 s seek and OD_SEEK_VIDEO=off's opening, never
# pooled blind and never against od-baselines/5bc3b0a's third window), scored against the
# truth tables with ring, wedge, phantom and silence split apart and segmentation counted
# apart again (#1552). What is asserted is that each census is an instrument, that the pin
# restores the vote, and that every published score is the column its own path= names;
# accuracy is REPORTED, because a harness that failed on it would be deciding the issue by
# its own threshold. Seven whole-clip replays, i1511's shape and cost: since #1674 the
# five over rig-20260918 and rig-20260922 plus rig-20260929 (180 s, NOT annotated, so
# censused by visit order) in both windows. The ACCURACY line pools all three fixtures;
# POOLED-r18+r22 is the pre-#1674 pool, kept comparable.
#
# MEASURED, #1341's rule: 690 s wall on a quiet 4-core box for the five replays
# (2026-09-25); 1170 s for the seven (2026-09-29, run_all 1555-bakeoff on #1674's branch,
# host 70% busy, load 5.5 at the end), which is 97.5% of the 1200 s default -- so the
# `slow` line is twice the measured cost, #1341's rule, rather than a default it would
# meet on the first busier box.
tester 1555-bakeoff       "bash '$T/i1555_run.sh'"
slow 2400
# #1556: a score whose uncertainty crosses a wire says so. The crossing is measured ACROSS
# the boundary that could flip the call -- a ring wire radially, a sector wire tangentially
# -- rather than against the longest axis of the error ellipse whichever way it points, and
# it is floored by measurement (#1511's finding, one stage on). A flagged dart names BOTH
# candidates, read back through the same fit and the same anchor. One compile, four runs of
# the same binary: the tree's rule, the OD_WIRE_FLAG=sigma-major pin restoring #1555's
# major-axis test, and TWO mutation proofs with their predicted failure counts -- the
# pin's, and this issue's own (OD_ENTRY_SIGMA=zero empties the flag census), the second
# stated as arithmetic on the flag-sensitive count the check prints. Not a unit_check.sh
# row because the measurement is that set of runs on one binary (i1518_check.sh's and
# i1555_check.sh's reason). Costs one compile plus wire_model.cpp.
tester 1556-flag          "bash '$T/i1556_check.sh'"
# #1556's fixture half: the flag census over both ground-truthed fixtures in BOTH
# calibration windows (#1551), with the flag rate reported honestly, the catch table
# (flagged against wrongly-scored) on the matched darts, #1555's rule computed on the SAME
# dart in the same process so the two rates are one comparison, and the threshold sweep so
# moving k is a decision taken on a table. The fifth replay is the MUTATION:
# OD_ENTRY_SIGMA=zero must empty the flag census while the same darts are still called.
# What is asserted is that each census is an instrument, that the mutation empties it, and
# that every flagged dart names two candidates; the flag rate is REPORTED, because a
# harness that failed on it would be deciding the issue by its own threshold. Five
# whole-clip replays, i1511's shape and cost.
#
# MEASURED, #1341's rule: 751 s, 1079 s and 1131 s wall over three whole runs of the wired
# tree on 2026-09-25 -- the spread is the box's load and not the tree's -- against the
# 1200 s default. No `slow` line: 1200 has not been exceeded, and #1341's budget is twice
# the limit that really failed rather than twice the cost measured here. All three numbers
# are written down rather than the best one, because the spread is what tells whoever first
# meets a `no answer in 1200s` that this row had 69 s of headroom on a busy box and that
# the remedy is a quiet box rather than a bug hunt.
tester 1556-flagcensus    "bash '$T/i1556_run.sh'"
# #1586: why the geometry refuses a dart, and the composite rescue of the dominant cause
# (OD_AXIS_RESCUE=on, opt-in: the default binary is the pre-#1586 exclusion). The pure half
# holds the rescue on built figures (a dart with something linked alongside is recovered
# onto the dart; two objects stay refused; rescue off is the plain fit). The fixture half is
# eight whole-clip replays -- both fixtures, both windows, rescue on and default -- asserting
# the default prints no rescue, the rescue fires, and TOO-FEW-CONSTRAINTS falls; the
# published before/after and every changed dart are reported by name. MEASURED wall: 856 s
# for the fixture half on 2026-09-25 (one run, box shared with another agent's censuses),
# so 1800 s is about twice that, #1341's rule.
tester 1586-rescuecheck   "bash '$T/unit_check.sh' 1586"
tester 1586-rescue        "bash '$T/i1586_run.sh'"
slow 1800
# #1649: dart_processing's even-kernel CLOSE/OPEN chain translates every fresh figure by
# (+4, +4) px, and the fitted axis inherited it. The pure check runs that chain on built
# figures and holds OD_AXIS_UNSHIFT's correction (shaft_axis.hpp, AxisParams::support_shift_px).
tester 1649-unshiftcheck  "bash '$T/unit_check.sh' 1649"
# #1652: the chain itself made translation-free (OD_MASK_UNSHIFT=on, cleanFreshMask in
# dart_processing.hpp): the bar moves (0, 0), the shape is the old chain's moved (-4, -4),
# and OD_AXIS_UNSHIFT is ignored beside it.
tester 1652-maskcheck     "bash '$T/unit_check.sh' 1652"
# #1518: the CLEAN reference adopts the scene at every reconciled CLEAN, and a takeout on
# a board the reference no longer matches is read from the DIRECTION of change -- a
# dart-sized simultaneous fall on a quorum of cameras -- rather than from its size, which
# #1514 refused by overlap. One compile of dart_processing plus three runs of the same
# check binary: the tree's rule, the OD_CLEAN_REFERENCE=calibration pin reproducing
# #1514's stall, and the mutation proof with its prediction stated before the run. Not a
# unit_check.sh row because the measurement is that TRIPLE on one binary, and
# unit_check.sh compiles and runs a check once (1450-seal's reason).
tester 1518-reference     "bash '$T/i1518_check.sh'"
# #1552: #1518's residual -- a takeout whose cameras fall in DIFFERENT windows, which is
# how rig-20260922's boundary between thrown visits 1 and 2 produced no END in either
# calibration window. A reversion CLEAN vote is now remembered into the next two windows
# (cleared by a reconciled CLEAN or a tipped advance; a tip-less advance is the takeout's
# own motion and does not clear it). One compile of dart_processing plus three runs of
# the same check binary: the tree's rule, the OD_REVERSION_MEMORY=off pin reproducing the
# merged boundary, and the mutation proof with its prediction stated before the run --
# i1518_check.sh's shape, for its reason.
tester 1552-memory        "bash '$T/i1552_check.sh'"

# #1450: the sealed geometry fingerprint, in BOTH spellings on one binary. A harness of
# its own rather than a row in unit_check.sh, because the measurement is a PAIR of runs --
# plain and OD_SEAL=star -- and unit_check.sh compiles and runs a check once. Costs a
# compile and two milliseconds, like the pure checks above it, and it also holds the
# census that keeps the seal unpersisted: the issue's whole stated cost was a board
# reading an old spelling off disk, and there is no disk.
tester 1450-seal          "bash '$T/i1450_seal_check.sh'"

tester 1258-choice        "bash '$T/i1258_check.sh'"
tester 1319-findings      "bash '$T/i1319_run.sh'"
tester 1320-speck         "bash '$T/i1320_run.sh'"
tester 1323-offaim        "bash '$T/i1323_run.sh'"
tester 1318-webcam        "bash '$T/i1318_run.sh'"
tester 1338-partial       "bash '$T/i1338_run.sh'"
tester 1331-framing       "bash '$T/i1331_run.sh'"
tester 1340-floor         "bash '$T/i1340_run.sh'"
tester 1392-annulus       "bash '$T/i1392_run.sh'"
tester 1393-carve         "bash '$T/i1393_run.sh'"
tester 1394-windows       "bash '$T/i1394_run.sh'"
# #1407: the fourth window, the outer cutoff, drawn at the board's rim in board radii
# against the length #1423's ring identity licenses. #1394's instrument on both fixtures and
# on one binary, OD_COLOUR_CUTOFF=frame as the falsifier. MEASURED 2026-09-29 on the 4-core
# box at load 6-8: 162 s, rc=0.
tester 1407-cutoff        "bash '$T/i1407_run.sh'"
# #1437: a fixture answers for every clip it holds. It runs the detector once per fixture,
# once more against a fixture with a clip that sees no dartboard, then ten times over held
# frames, and finally calibrates ninety single frames directly. MEASURED 2026-09-20 on the
# 4-core box, to completion, rc=0: wall 284.8 s at host_busy_pct=60.2, so it takes no
# `slow` -- it sits well inside the default 1200 and the number is here rather than in
# nobody's head, which is how 1317-asan's 1200 got to be wrong.
# #1607: its census half runs INSIDE $OD_IMAGE, twice (the tree, then the planted copy),
# because it was a host python3 and read rc=49 on the box that runs the suite.
# #1632: under #1631's 31-look default the gate of 2026-09-26 reported `no answer in
# 1200s` with every assertion it had reached green, and phase D never started. MEASURED
# 2026-09-27 on the 4-core box, in a gap nothing else ran in, to completion, rc=0: wall
# 1472 s at load 1.7-4.8 (host_busy_pct=49.3) -- A and B 2 min, C's fifteen holds 12 min,
# D's nine-clip wire census 10 min. So the 1200 that failed is below what a quiet box
# needs, and twice it would leave 1.6x; the budget is twice the measured figure instead.
tester 1437-fixture       "bash '$T/i1437_run.sh'"
slow 3000
tester 1441-region        "bash '$T/i1441_run.sh'"
# #1442: twenty is a ceiling as well as a floor. It calibrates the same ninety single
# frames #1437 does, TWICE -- once under OD_WIRE_COUNT=atleast, which is the one-sided
# test every commit before that issue asked, and once as this tree is -- so both censuses
# come off one binary and differ by one comparison and nothing else. Plus a pure check of
# the count, the two guards it decides and a dart, run four ways including one deliberate
# mismatch that must FAIL. MEASURED 2026-09-20 on the 4-core box, to completion, rc=0:
# wall 110 s -- it starts no detector and reads no build/opendartboard.
# #1632: that was before #1498's number reader ran on every calibration (#1629), and the
# 270 calibrations here are now the whole cost. MEASURED 2026-09-27 on the 4-core box, to
# completion: wall 1549 s at load 4-15 (another session's replays alongside), so this is a
# CEILING rather than a quiet figure. It had been killed at ~1133-1200 s. The budget is
# twice the measured ceiling. (The row is red on its own section C, #1658 -- no frame
# proposes more than twenty any more -- which is a finding, not a budget.)
# #1658 (2026-09-28): the census (B) and its vacuity check (C) are retired, because the
# footage no longer reaches the case, and the census program is no longer built. What is
# left is the pure check, A. MEASURED 2026-09-28 on the 4-core box, to completion, rc=0:
# wall 57 s at load 5.7-8.0 (#1662's replays alongside). Twice that is 114 s, well inside
# the default 1200, so the `slow 3100` #1632 gave it is gone with the cost it was for.
tester 1442-count         "bash '$T/i1442_run.sh'"

# #1423: which ring the calibration stage measured -- the doubles ring or the treble
# ring -- read from the image rather than from a constant fitted to a rig. Its statistic
# is `reach`, the outermost radius carrying colour at the 90th percentile over 720 rays,
# in spans; the two fixtures sit on the two values the millimetres predict (1.0 and
# 170/107) with a factor of 1.61 of clear air between them.
#
# Registered here because it was NOT: #1423 shipped `i1423_run.sh` and no line in this
# file, so the label existed and the suite would never have run it -- a tester that
# cannot be reached is the same as one that cannot fail (#1463). Found by #1467's agent,
# which is stacked on #1423 and read the file for its own registration.
#
# Measured on the 4-core box at load 9.62: 213 seconds.
tester 1423-ringidentity  "bash '$T/i1423_run.sh'"
# #1748: a doubles span the ring identity calls TREBLE (red in the room past 1.26 spans)
# must not build the plane at 1.589 of the traced doubles ring, and a fit whose own
# fitted ring sits further from its wire than the ring is wide is refused by name. No
# recording shows it, so the frame is planted: rig-20260929's camera 2 (the physical
# camera the live log of 2026-10-08 numbered 1) with a red arc painted at 1.30..1.45
# spans. Compiles the calibration sources directly, like 1423; no detector binary, so
# OD_SKIP_BUILD changes nothing. Builds the census three times (this tree, the two
# planted trees) and calibrates four frames. MEASURED 2026-10-08 on the 4-core box,
# alone, to completion: 718 s at load 6.8. Under the whole-tree gate's load (25 on
# 2026-10-09, an ASan tester alongside) it was cut at the 1200 s default inside section 4,
# so the `slow` line is twice the measured cost, #1341's rule.
tester 1748-scale         "bash '$T/i1748_run.sh'"
slow 1500
# turnaus#2003: the club's Harrows board, off the board's own start-up pictures of the
# evening camera 1 was set aside (testers/fixtures2003/, three stills, 2026-11-17 21:12).
# Camera 1's lamp-lit black beds key red and bridge its rings into one region; a camera
# refused at the ring is read a second time with the dark red set aside. Asserted: under
# the OD_RED_KEY=first pin camera 1 is refused at the ring (the control -- a camera 1 that
# calibrates as keyed means the pictures no longer hold the fault), unset it calibrates
# with its bull within 5 px of (698,297) and says once that it was read twice, and
# cameras 2 and 3 are byte for byte what the pin reads; and a picture both readings refuse
# (the middle of camera 1's board alone) logs unset what it logs under the pin, line for
# line. Compiles the calibration sources directly, like 1748; no detector binary, so
# OD_SKIP_BUILD changes nothing. One compile and eleven stills. MEASURED 2026-11-18 on the
# 4-core box at load 7-10 with another session's work alongside, rc=0: 225 s wall with nine
# of the eleven stills (before the twice-refused picture was added), nearly all of it the
# one -O1 compile. No `slow`: well inside the default 1200.
tester 2003-harrows       "bash '$T/i2003_run.sh'"

# turnaus#2093: a camera the colour method refuses is tried with the black-and-white fit.
# Nine stills (the club's Harrows three, the trial's six Winmau) as they are, under warm,
# very warm and colourless light, and two with no board: asserted that the pin
# (OD_GREY_FIT=off) refuses all 27 lit pairs, unset rescues all 27 by the fit on colour's
# bull and wedge 20, the stills as they are read byte for byte as the pin reads them, and the
# no-board pictures stay refused with the fit's match said. Compiles the calibration sources
# directly, like 2003-harrows; no detector binary, so OD_SKIP_BUILD changes nothing.
tester 2093-greyfit       "bash '$T/i2093_run.sh'"
# turnaus#2094: every camera the colour method calibrates is fitted again by the
# black-and-white fit after the seal, on a thread at the lowest priority, and a GREY CHECK
# line says how far apart the two place the bull and the doubles ring and what the fit
# matched. build/opendartboard on rig-20260918: the whole clip with the check and under
# OD_GREY_CHECK=off (the control: same seal, same SCORE lines, no GREY CHECK line), and a
# one-cycle start that stops while the check is fitting (says which cameras went unchecked,
# exits 0, no more than 15 s later than the pin). MEASURED: see docs/rig.md, turnaus#2094.
tester 2094-greycheck     "bash '$T/i2094_run.sh'"

# #1467: the wire stage fits a twenty-fold model instead of counting to twenty. Six
# sections, the last of which plants a board plane built with no bull in it -- #1466's
# affine unprojection -- and asserts section 1 could not have passed on that tree. It
# builds the census three times (this tree, the counting falsifier's run is the same
# binary, the planted tree) and runs eighteen calibrations per build; it never starts
# the detector binary, so OD_SKIP_BUILD makes no difference to it. Measured on the
# 4-core box at load 9: 269 seconds.
tester 1467-wiremodel     "bash '$T/i1467_run.sh'"
# #1733: a camera a later look sealed is not the board's fault. Three detector runs with
# the Turnaus stub and #1383's notify listener attached: 1331's edge clip (rescued, then
# refused by the vote -- BOARD FAULTED and STATUS= must be the gate's sentence), 1331's cut
# clip (refused on every look -- the camera's own sentence, as before), and rig-20260922
# rescued 3 of 3, beating READY, then nudged into BOARD MOVED, which BOARD FAULTED and
# STATUS= must name. Every beat body is held to {condition, cameras, version} (version
# since turnaus#1882: about the build, never the fault). Red on 778dd19 on
# exactly the rescued halves. MEASURED 2026-10-03 at load ~5-6: 178-193 s wall.
tester 1733-rescued       "bash '$T/i1733_run.sh'"
tester 1358-window        "bash '$T/i1358_run.sh'"
tester 1355-bounds        "bash '$T/i1355_run.sh'"
tester 1348-quorum        "bash '$T/i1348_run.sh'"
tester 1372-cached        "bash '$T/i1372_run.sh'"
# #1451: whether the board says AT START how many of its cameras a dart can be SCORED
# from. #1449 one field over and worse -- a camera refused by `scorePoint` contributes
# nothing at all rather than an asserted 20, and the refusal is log_debug. Six detector
# runs plus a compile of the branch point, on mocks/rig-20260918, whose camera 3 finds
# twenty-one wire boundaries. The board is built from that fixture's own cache, written by
# a binary with #1442's OD_WIRE_COUNT=atleast set and read by one without it, because the
# cache is the only door into the state: a freshly calibrated camera with a ring that is
# not whole is refused by `calibrateSingleCamera` and never reaches the census.
# MEASURED 2026-09-20 on the 4-core box, to completion, rc=0: see the line below for the
# number, recorded here rather than left in nobody's head (how 1317-asan's 1200 got wrong).
tester 1451-scoring       "bash '$T/i1451_run.sh'"
# #1485: which ring a fitted contour really is, and what radius a dart is therefore
# judged against. On mocks/rig-20260918 the ellipse named the 25 ring was fitted at 0.97,
# 0.61 and 0.34 of the board where the millimetres put it at 0.0935, so eight of nineteen
# darts on that footage were published OUTER -- a score of 25 at the Turnaus door. Six
# sections: the ring census on both fixtures, the departure as a factor, the scoring
# sweep, OD_RINGS=asfitted as the falsifier, two whole-footage detector runs, and a
# planted band that cannot refuse. Sections 1-4 and 6 need no detector binary; section 5
# runs build/opendartboard over the rig footage twice at OD_MAX_CYCLES=6000, which is what
# reaches all seven visits -- 1200 reached four and the truncation was invisible.
tester 1485-rings         "bash '$T/i1485_run.sh'"
# #1489: whether a camera that published a 25 is a camera that measured a wedge. It was:
# the vote split the cameras on `wedge_asserted` alone, so a BULL or an OUTER -- scored by
# the ring ellipses with the angular ruler never asked -- landed in the bucket called
# `measured` and earned 0.7, or 0.9 with a second camera agreeing. On mocks/rig-20260918
# under #1485's OD_RINGS=asfitted that is eight darts of eighteen, in a run where not one
# wedge was measured anywhere, so a geometry change pushing MORE darts into the 25 ring
# read as the anchor improving. Five sections: the vote, the reading on a synthetic board
# anchored and not, OD_RING_ONLY=counted as the falsifier, three whole-footage detector
# runs at OD_MAX_CYCLES=6000, and two planted lines that delete the distinction at source.
# Sections 1-3 and 5 need no detector binary and cost a compile each. Section 4's three
# needle checks are HISTORICAL since #1825: OD_RINGS=asfitted no longer puts a 25 back on
# this fixture, so its figures are printed and the full-clip and no-wedge checks asserted.
tester 1489-ringonly      "bash '$T/i1489_run.sh'"
# #1490: how far apart two cameras place ONE dart, in millimetres, through #1467's
# planeOf() and through the BoardPosition the scorer already computes, side by side. A
# PROBE: it changes nothing, it asserts no threshold on the spread -- ADR-0084 s4 defers
# that deliberately, and a number chosen from one fixture is #1322 -- and what it does
# assert is its own instrument: three cameras calibrated, a plane on at least two of them,
# and at least one dart placed by two cameras, because a census that compared nothing has
# measured nothing. It needs no detector binary and OD_SKIP_BUILD changes nothing about
# it: it compiles the calibration and detection stages and replays the whole of
# mocks/rig-20260918 through them, to the end of the footage and with no cycle cap.
# turnaus#1863: the census winds the motion clock (testers/replay_clock.hpp) and the row pins
# OD_MOTION_CLOCK=capture beside the window pin, asserting the clock was wound. Measured
# 2026-10-14 on a quiet box: the same 63 readings and 21 darts on either clock; the pin moved
# no figure and took the box's load out of the four motion timers. MEASURED: 160 s, rc=0.
tester 1490-spread        "bash '$T/i1490_run.sh'"
# #1492: WHAT each camera found on the darts where they disagree most -- the first half
# of that issue is a measurement and not a repair. It splits #1490's census by whether any
# camera placed the dart OFF the board, prints the mechanism census dart_processing keeps
# about its own figure (OTHER-PIECE: the published tip is not a point of the contour the
# centroid was measured from; FLOOR-BOUND: the tip moves when the 400 px contour floor is
# removed), and asserts the two things that are claims rather than constants -- that the
# two populations are disjoint, and that NO off-board reading came out of a whole single
# figure, so no third mechanism is hiding in this fixture. It then measures the obvious
# repair instead of arguing about it: OD_TIP_PIECE_FLOOR=0 on the same binary, which moves
# readings and does NOT reduce the off-board count (#1322). No detector binary, no cycle
# cap, mocks/rig-20260918 only (#1478); two full replays of the clip. Claim TWO and the
# floor experiment are HISTORICAL since #1824 -- printed with #1492's figures beside
# main's and not asserted, because no switch on main restores the stage they measured.
tester 1492-tips          "bash '$T/i1492_run.sh'"
# turnaus#1838: one probe binary replays mocks/rig-20260918 on a quiet container and again
# under busy loops it makes inside its own --cpus=2 quota, and the two must publish the same
# darts. OD_WINDOW_UNIT=cycles took the WINDOWS off the wall clock; the cooldown, the spike
# window, the safety timeout and the body-window vote are still milliseconds of the motion
# clock, so the asserted pair runs on OD_MOTION_CLOCK=capture, which the probe now winds
# (testers/replay_clock.hpp). Its instrument checks: the clock was wound (not read 0 all
# the way through, #1535's capture-clock probe), and the load really slowed the replay.
# MEASURED 2026-10-14 on the 4-core box: 459 s, rc=0. No `slow`. No detector binary;
# OD_SKIP_BUILD changes nothing.
tester 1838-replay-noise  "bash '$T/i1838_run.sh'"
# #1493: whether the three board planes compose into camera poses good enough to
# TRIANGULATE -- rays from two cameras at one dart, intersected, and the residual reported
# in millimetres per dart. #1490's harness with one extra column: the same replay, the same
# stages, the plane printed as a matrix rather than as its two scalars. A PROBE, on the
# same terms -- it changes nothing, asserts no threshold and concludes no architecture
# (#1488 is the decision and it is the maintainer's). Residuals are partitioned by whether
# both cameras put their tip on the board and the counts are said plainly, because #1492
# measured the between-camera tip spread at median 73.6 mm and a residual from a wrong tip
# is not evidence about a pose. Section 1 is the control: the same arithmetic asked about
# three cameras whose poses are known by construction, which is what makes a residual on
# the real rig mean anything. No detector binary; OD_SKIP_BUILD changes nothing.
# turnaus#1863: the census winds the motion clock and the row pins OD_MOTION_CLOCK=capture,
# as 1490-spread does; 63 readings and 21 darts identical on either clock (2026-10-14), so
# no residual moved. MEASURED: 158 s, rc=0.
tester 1493-rays          "bash '$T/i1493_run.sh'"
# #1494 and #1495: the two mechanisms #1492 measured and refused to repair, repaired
# together and measured against the tree that had neither. FOUR replays of
# mocks/rig-20260918 on ONE binary -- the 2x2 of the two pins, because #1492 stopped
# precisely BECAUSE the two faults pull against each other and a report measuring both
# repairs together could not say whether one had been traded for the other. Every claim it
# makes is a comparison between two arms or an exact fact about one reading; there is no
# millimetre threshold in it (#1322, #1478). No detector binary; OD_SKIP_BUILD changes
# nothing. MEASURED on the 4-core box: see the pull request for the recorded line. The
# claim that the worst tipGap falls from AA to BB is HISTORICAL since #1823: on cycle
# windows every arm reads 172 px on dart 17 camera 3, so it is printed and not asserted.
# turnaus#1863: the row pins OD_MOTION_CLOCK=capture as 1492-tips does; until then its four
# replays ran the cooldown, the spike window, the safety timeout and the body-window vote on
# wall time. Measured 2026-10-14 on a quiet box: no arm moves on the capture clock -- the four
# arms' table and all 4x63 readings are byte-identical to the wall-clock run. 358 s, rc=0.
tester 1494-figure        "bash '$T/i1494_run.sh'"
slow 2400
# #1497: whether the board's PRINTED NUMBERS are legible at all, and how big one is in
# pixels. #1498 would anchor the board by reading them instead of by finding four clip
# wires, and nobody had established there was anything to read. #1493's calibration half
# with the replay removed -- the averaged frame the detector really calibrates on, because
# anchoring happens once -- cut into the twenty cells of the annulus between the doubles
# (170 mm) and the rim (225.5 mm), each one measured for depth, width, scale, obliquity and
# whether it is inside the frame at all, and each one SAVED as a crop so a person can judge
# legibility rather than take a number's word for it. Both fixtures: the rig, which is what
# #1498 is about, and the shipped mocks as the contrast, because they anchor today. A
# PROBE on #1493's terms -- it changes nothing, it builds no reader (no OCR, no template
# matching, no classifier), it asserts no threshold and it concludes nothing. No detector
# binary; OD_SKIP_BUILD changes nothing.
tester 1497-numbers       "bash '$T/i1497_run.sh'"
# #1498: whether the board's printed numbers say WHERE THE SEQUENCE STARTS, which is the
# anchor, and how strongly. #1497 established the numbers are legible; this reads them --
# twenty candidate rotations (forty, because the half-turn a glyph lands at in a rectified
# cell is measured rather than assumed) scored against the sequence the scorer already
# carries, over cells the wire model's own plane rectifies into board space. Four things
# it asserts and none of them is a number off this footage: that every camera of both
# fixtures produced twenty cells and read them; that the reader scores HIGHER on the
# number ring than the same reader on an annulus with no numbers printed in it, which is
# the only thing that tells reading numbers from scoring twenty cells of anything; that
# the reader and the four clip wires agree on mocks/cam_2, the one camera in this
# repository that anchors itself; and that OD_NUMBER_ANCHOR=off on the same binary reads
# nothing. Section 3 prints the sweep the cut came from. No detector binary;
# OD_SKIP_BUILD changes nothing.
tester 1498-anchor-read   "bash '$T/i1498_run.sh'"
# #1501: the board says which board it is looking at, once per start and at default level:
# the one supported board's shape (Winmau Blade 6: numbers read, no wire ring), another board
# scored best-effort (the Unicorn mocks: numbers read beside clip wires), or NOT recognised --
# a WARN naming OD_CAMERA_WEDGES as the remedy, measured with #1498's numberless-annulus
# control on the rig. A pure check of every verdict first, then four calibration-only starts.
tester 1501-board-named   "bash '$T/i1501_run.sh'"
# #1487: a dart whose wedge nobody measured is said to be one -- once per run, in words, at
# default level (#1346's asserted 20 stands; this is the sentence that goes with it). The
# pure notice on this tree and under OD_ASSERTED_WEDGE=unsaid (the falsifier: the board
# before #1487), then three whole-clip runs of mocks/rig-20260918 -- as recorded (every
# wedge measured: the control, never marked), with OD_NUMBER_ANCHOR=off (every dart
# asserted: said ONCE), and that again under the falsifier (said never, same SCORE lines)
# -- then two planted headers, the latch and the mark, each shown red.
tester 1487-asserted-said "bash '$T/i1487_run.sh'"
# #1474: whether the board SENDS how many of its cameras a dart is scored from. #1343
# shipped the server half -- Turnaus stores the census and the marking page draws it -- and
# no board ever posted it, so the feature was live and inert and every board read as
# unknown. Four detector runs on one binary: a board whose cameras never open (the census
# must be ABSENT, never three noughts), the same binary under OD_BEAT_CAMERAS=0 (the
# pre-#1474 body, which is both the falsifier and the fleet mid-upgrade), the shipped mocks
# (scoring equals fitted) and mocks/rig-20260918 (which was fewer scoring than fitted,
# because #1442 refused cameras 1 and 3; #1672, 2026-09-29, retired that control because
# the rig no longer refuses a camera, so "scoring equals fitted" now has none). Every assertion reads the BODY that arrived at the stub, which
# models App\Autoscoring\CameraReport to the comparison -- a 422 there would cost the club
# the board's condition as well as its count.
# MEASURED 2026-09-20 on the 4-core box: see the recorded line in the pull request.
tester 1474-beat-census   "bash '$T/i1474_run.sh'"
# turnaus#1882: whether the board SENDS which build it runs. Turnaus has kept a beat's
# `version` since #1304 and no board sent one, so every board read "has not said what
# version it runs". Pure half: the exact body beat_body.hpp builds, with a census and
# without one, the 64-character cut StatedVersion asks for (a longer string is a 422 that
# costs the condition too) and the escape, compiled with -DAPP_VERSION, plus three mutated
# scratch copies each predicted red. Wire half: build/opendartboard against the stub (which
# models StatedVersion), a board that cannot count and one that does; every beat must state
# exactly what that binary's --version prints.
tester 1882-beat-version  "bash '$T/i1882_check.sh'"
# #1484: HOW a run's darts were scored, not only what they scored. chooseScore has
# published the distinction since #1346 -- 0.9 two or more cameras measured a wedge and
# agreed, 0.7 measured with no two agreeing, 0.5 no camera measured a wedge at all -- and
# nothing read it, so a wrong score and no anchor at all were indistinguishable from
# outside. Two detector runs on one binary: mocks/rig-20260918 to the END OF ITS FOOTAGE,
# which is the only footage here whose real darts are recorded and so the only one the
# accuracy half can be asked of, and the shipped mocks under a cycle budget, whose figures
# carry #1478's caveat and whose run is where the truncation notice is proved to fire.
# It asserts NOTHING about the numbers (#1322) and fails on a run it could not read.
# #1584: since #1555 the confidences mean different things on the two publishing paths,
# so every dart is censused under the path its own PATH line names, and a dart not
# published under the geometry-first rule the census is told of fails the row by name
# (PATH-MISMATCH) -- proved to fire on the rig log itself, censused as the vote's.
# MEASURED 2026-09-21 on the 4-core box, to completion, rc=0: wall 112.6 s at
# host_busy_pct=71.5 and load_at_end=7.05 -- a CONTENDED box, with another agent's tester
# container up alongside it throughout. So it takes no `slow`: it sits well inside the
# default 1200 even there, and the number is here rather than in nobody's head, which is
# how 1317-asan's 1200 got to be wrong.
tester 1484-confidence    "bash '$T/i1484_run.sh'"

# #1514: the rig-20260922 stall census, which #1518 flipped from a reporter into a check:
# a whole-clip run of the fixture whose calibration held a parked dart, asserting that
# some window reads CLEAN and some END publishes -- the two figures that were 0 for the
# life of the stall. One detector run of the whole clip, i1484's shape and cost.
# Registered here by #1518 because it was NOT: #1514 shipped i1514_run.sh and no line in
# this file, so the label existed and the suite would never have run it -- a tester that
# cannot be reached is the same as one that cannot fail (#1463, 1423-ringidentity's
# story retold).
tester 1514-stall         "bash '$T/i1514_run.sh'"
# #1551: admission at the coherence gate is deterministic on recorded input, held there.
# The admitted-0.873/refused-0.578 flip the issue was filed on was two BINARIES -- the
# DEBUG_SEEK_VIDEO build define moves the thirty-frame calibration window from the
# clip's opening to ~3 s in, and od-baselines/5bc3b0a was cut with a build that did not
# carry it while every registry run does. Five calibration-window runs per rig fixture
# on this build must be byte-identical in their admission transcripts, every wire-model
# line must say its margin, and the same binary under OD_SEEK_VIDEO=off must reproduce
# the flip (rig-20260922 camera 1 admitted at the opening) -- so any FUTURE source of
# admission variance (a cv:: parallel path, iteration order, uninitialised state) goes
# red here by name. Eleven calibration-window runs, no whole-clip replay.
# MEASURED 2026-09-24 on the 4-core box: 235 s, well inside the default 1200.
tester 1551-admission     "bash '$T/i1551_run.sh'"
# #1605: rig-20260922's camera 1 is set aside in the dev window because visit 1's 16
# stands with its barrel through that camera's bull from f64 until the pull at f203-241,
# and #1445's twelve looks end at f179. The look census names the refused run (24 looks);
# the 31-look budget (the default since #1631; it was opt-in behind OD_LOOK_BUDGET=1605)
# calibrates camera 1 on the predicted look with the opening window's figures; the pin
# OD_LOOK_BUDGET=12 restores the old default's 2 of 3; rig-20260918 and rig-20260922's
# opening are byte-identical either way. One look census and eight calibration-only runs, no
# whole-clip replay.
# MEASURED 2026-09-25 on the 4-core box at load ~6: 478 s (and 623 s on the first run, at load 6-11), inside the default 1200.
tester 1605-looks         "bash '$T/i1605_run.sh'"
# #1618: why #1605's opt-in made rig-20260922 dev worse. A dev build seeks its three file
# cameras to frames 90, 84 and 79 and never brings them back into step, so once camera 1
# votes, a throw is called by camera 1 and again by cameras 2 and 3 eleven frames later
# (echo windows). The alignment after calibration (the default since #1631; OD_SEEK_ALIGN=off
# is the pin) reads above 15/23, and against both pins loses exactly v7.2 (#1628; v8.1 was
# repaired by #1627). Three whole-clip replays and one calibration-only run, each with
# #1662's motion switches pinned off (OD_SETTLE_EXPOSURE=off OD_TAKEOUT_REREPORT=off), the
# configuration this was measured in.
# MEASURED 2026-09-25 on the 4-core box at load ~5: 552 s (9m12s with the build), inside the 1500 given.
tester 1618-thirdcam      "bash '$T/i1618_run.sh'"
slow 1500
# #1456: a camera refused on its averaged frame seals the look with the HIGHEST R of the
# budget, ties to the earliest, rather than the first look that passed -- which made the
# sealed geometry whichever frame first cleared the gate. 1456-lookchoice is the rule as
# arithmetic (look_choice.hpp: best-of, the tie-break, the twelve-look selection window
# that #1605's 31-look budget extends only for a camera that passed on none of it, and the
# OD_LOOK_SEAL=first falsifier). A compile and milliseconds.
tester 1456-lookchoice    "bash '$T/unit_check.sh' 1456"
# 1456-bestlook is the detector doing it: calibration-only runs of both rig fixtures in
# both windows, the tree's rule against OD_LOOK_SEAL=first and OD_CALIBRATION_LOOKS=once,
# recording the sealed look and the bull together, plus rig-20260922 dev under the pin
# OD_LOOK_BUDGET=12 (since #1631 the default is the 31-look budget). No whole-clip replay. OD_I1456_REPS=5 runs the decision's 5-per-arm
# experiment instead of the registered 2/1/1.
tester 1456-bestlook      "bash '$T/i1456_run.sh'"
# #1458: every camera that fits a perspective says its reprojection error at INFO --
# mean and worst over its correspondences, and how many there were -- and on the shipped
# mocks, where the first-pass fit is deterministic, the figure is asserted no worse than
# the recorded baseline with no tolerance. Both rig fixtures are run and their figures
# recorded, asserted on nothing yet (the decision of 2026-09-23, point 4). Four
# calibration-only runs; no whole-clip replay.
tester 1458-fit           "bash '$T/i1458_run.sh'"
# #1628: a lone vote reading within its sigma of a wedge wire (rig-20260922 dev v7.2, S3
# thrown, camera 1 S19 0.26 mm past the 3/19 wire). The check SAYS how close the lone
# reading was; the reselection to a camera clear of every wire was measured 1:1 over both
# fixtures and windows (dev v7.2 gained, opening v7.2 lost) and is off unless
# OD_LONE_WIRE=clear. The pure half: one compile, three runs, the mutation proof inside.
tester 1628-wire          "bash '$T/i1628_check.sh'"
# #1628's fixture half: rig-20260922 dev with both #1605/#1618 switches on, replayed
# default and OD_LONE_WIRE=clear, #1662's motion switches pinned off in both. Two
# whole-clip replays. MEASURED 2026-09-28 on the 4-core box at load ~6 (#1662): 478 s.
tester 1628-lonefix       "bash '$T/i1628_run.sh'"
# #1773: #1628's check measured WEDGE wires only, so live on 2026-10-10 a lone T19 3.1 mm
# inside the treble's inner wire, a lone OUTER 2.3 mm from the bull's wire and a two-camera
# OUTER 0.5 mm from it all published unflagged. A vote reading -- lone or consensus -- within
# its 5 mm sigma of a ring wire now publishes flagged with the ring across the wire as
# #1556's alternative, at 0.7; the score string does not move. The pure half: one compile of
# the tree plus two of a mutated scratch copy of the header (the wrong radius constant; the
# flag for lone readings only), predictions stated first, in i1628_check.sh's shape.
tester 1773-ringwire      "bash '$T/i1773_check.sh'"
# #1855: #1707's to-MISS half reads the lone reading's radius -- MISS inside 134.5 mm (the
# outer single's middle), as read at or beyond it -- so a real S20 at 0.926 stays S20 and
# the miss at 0.562 still publishes MISS. Behind OD_RIM_FALLBACK=on, default unchanged. One
# compile of the tree plus two of a mutated scratch copy of the header (the radius keeps
# nothing; the line moved in to the 25's wire), predictions stated first.
tester 1855-rimradius     "bash '$T/i1855_check.sh'"
# turnaus#1867: live on device/2, 2026-10-15, three misses published as scores through
# #1855's to-MISS window with OD_RIM_FALLBACK unset (rim-carried, 0 usable constraints, a
# lone reading inside 134.5 mm), and three hits with the identical story stood. By default
# the reading now publishes as read, FLAGGED WITH MISS. The pure half, rows read from that
# day's log (no replay: the kept frames are stills): one compile of the tree plus two of a
# mutated scratch copy of the header (the rule never fires; the radius ignored), each
# predicted to turn named rows red. No detector binary.
tester 1867-rimcontra     "bash '$T/i1867_check.sh'"
# turnaus#1875: on device/2 on 2026-10-16 two darts one camera read alone published unflagged,
# each "clear of the 5 mm sigma" by that camera's own ruler, and both were the wrong place
# entirely (S16 for an S20, S1 for a D20). The vote's lone reading now publishes flagged by
# default, its first candidate the alternative; anything already flagged keeps its own. A
# truth-line replay of device/2's 2026-10-15 and -16 corrected spans (rows in the tester; the
# frames are stills): one compile of the tree plus one of a mutated scratch copy of the header
# (the rule never fires), predicted to turn exactly 60 named lines red. No detector binary.
tester 1875-loneflag      "bash '$T/i1875_check.sh'"
# turnaus#1874: on device/2 on 2026-10-13..16 every geometric dart within ONE sigma of its wire
# was flagged -- the boards ran v0.1.15, whose unset OD_FLAG_SIGMAS is #1556's 1.0 -- and the
# band from 0.5 to 1.0 held one correction, a dart typed None. The default is now 0.6 (0.7
# from #1815). A truth-line replay of the three days' corrected spans (409 flagged geometric
# darts, rows in the tester): flags at 1.0, 0.7 and the default, and the corrected darts that
# lose their flag; one compile of the tree plus two of a mutated scratch copy of the header
# (the default back at 0.7; at the issue's 0.5), each predicted to turn named lines red. No
# detector binary.
tester 1874-flagwidth     "bash '$T/i1874_check.sh'"
# turnaus#1781: a takeout's arm voted to the board as a dart, either side of the END (live
# on 2b56b48: a D11 0.7 s before it, an S2 1.0 s after it). OD_BODY_WINDOW (off by default)
# holds an advance a body-sized fresh figure voted (15% of a board) or one within 1500 ms of
# a reversion END. The pure half: one compile of the tree plus four of a mutated scratch
# copy of dart_processing.hpp -- each constant moved both ways, each predicted to turn
# exactly one named assertion red (the live phantom or the fixture's nearest dart). No
# detector binary; OD_SKIP_BUILD changes nothing about it. MEASURED 2026-10-11 on the
# 4-core box at load ~6-11, rc=0: 33 s wall.
tester 1781-body          "bash '$T/i1781_check.sh'"
# turnaus#1793: after "there was no dart there", the visit's real third dart is pushed.
# OD_PAST_THREE (off by default) lets a board at DART_3 vote, score and push an arrival like
# any dart; Turnaus counts it where a withdrawal left room and answers DROPPED otherwise
# (#1281), and the client says a DROPPED once per round. The pure half: a round (a phantom
# the player removes, then three real darts) replayed through the vote's own decisions in
# dart_processing.hpp with Turnaus's rule played beside it -- the real third dart pushed and
# written with the switch on, not with it off -- one compile of the tree plus five of a
# mutated scratch copy, each predicted to turn named assertions red. No detector binary;
# OD_SKIP_BUILD changes nothing about it. MEASURED 2026-10-11 on the 4-core box at load
# ~17 with a bakeoff alongside, rc=0: 71 s wall.
tester 1793-pastthree     "bash '$T/i1793_check.sh'"
# turnaus#1783: a takeout of three surround misses opened no event (live on 2b56b48, 16:51: the
# visit's END came 18 s and one takeout late). The motion figure is counted inside the double,
# the dart counts since #1689 to the rim. OD_MOTION_REGION=rim (off by default) counts the motion
# figure to the rim as a share of the double's area. The pure half: the masks and the share on
# rig-20260929's camera-2 ellipse, one compile of the tree plus four of a mutated scratch copy of
# motion_processing.hpp, each predicted to turn exactly one named assertion red. No detector
# binary; OD_SKIP_BUILD changes nothing about it. MEASURED 2026-10-11 on the 4-core box at load
# ~15-17 with a bakeoff and a build alongside, rc=0: 45 s wall.
tester 1783-region        "bash '$T/i1783_check.sh'"
# turnaus#1820: a takeout reconciled CLEAN BY REVERSION with darts still in the board, #1518
# adopted those frames as clean, and the darts were published again as they were pulled (live
# on casual board 20, 2026-10-11 00:57: an S7 0.0 px and an S13 9.2 px from the visit before).
# OD_REREAD_HOLD (off by default) holds a first dart within 6000 ms of a reversion END that is
# within 12 px, through the same camera, of a dart of the visit that END closed, and withdraws
# its advance. The pure half: the rule and the memory replayed over board 20's live visits, one
# compile of the tree plus seven of a mutated scratch copy of dart_processing.hpp, each
# predicted to turn named assertions red. No detector binary; OD_SKIP_BUILD changes nothing
# about it. MEASURED 2026-10-11 on the 4-core box at load ~16-22, rc=0: 152 s wall.
tester 1820-reread        "bash '$T/i1820_check.sh'"
# turnaus#1821: a dart in the board published as an unflagged MISS by the rim-only carry (live on
# casual board 20, 2026-10-11 00:59:28: thrown S13, `RIM CARRIED` with 1 of 3 cameras clearing the
# scoring floor, 1 usable constraint, no camera's reading in the vote). OD_RIM_OFFER (off by
# default) flags that MISS with the single of the wedge the one scoring-area camera's tip is in,
# where that camera offered a usable line; #1802's phantoms (not straight, 0 usable) are refused.
# The pure half: rim_offer::decide on board 20's windows, one compile of the tree plus eight of a
# mutated scratch copy of rim_offer.hpp, each predicted to turn named assertions red. No detector
# binary; OD_SKIP_BUILD changes nothing about it. MEASURED 2026-10-11 on the 4-core box at load
# ~10-13 with a bakeoff alongside, rc=0: 24 s wall.
tester 1821-rimoffer      "bash '$T/i1821_check.sh'"
# turnaus#1537: a visit that closes with fewer than three darts (live 2026-10-10: three visits
# whose miss landed beyond the rim and opened no event) publishes each unseen dart as MISS at
# 0.5, path "inferred", `"inferred": true` in the Turnaus body, before its END. OD_VISIT_FILL
# (off by default). The pure half: visit_fill::Ledger over the live session's three short
# visits and the shapes it must leave alone (whole, empty END, past three, the next visit, the
# switch off), and the body built from an inferred MISS; one compile of the tree plus eight of
# a mutated scratch copy, each predicted to turn named assertions red. Needs build/_deps (it
# links turnaus_client.cpp, compiled once and reused); no detector binary. MEASURED 2026-10-13
# on the 4-core box at load ~3 with another checkout's gate alongside, rc=0: 249 s wall; again
# 2026-10-14 over fork main 9e8b53a at load ~6, rc=0: 187 s wall.
tester 1537-visitfill     "bash '$T/i1537_check.sh'"
# turnaus#1802: a body at the board carried as three darts by the rim-only votes (live on casual
# board 20, 2026-10-11 01:02: three `I1707 RIM CARRIED` MISSes between two takeouts, camera 2 at
# 25,835 px, no camera clearing the scoring floor on a usable line). OD_RIM_BODY (off by default)
# holds such an advance when a voting camera's fresh figure is 11% of its board or more (#1781's
# measure, freshFigureIsBodySized). The pure half: rimCarryIsABody on the live windows, the
# largest fixture dart, a surround dart and #1821's S13, one compile of the tree plus five of a
# mutated scratch copy of dart_processing.hpp, each predicted to turn named assertions red. No
# detector binary; OD_SKIP_BUILD changes nothing about it. MEASURED 2026-10-12 on the 4-core box
# at load ~12-14 with two other agents' gates alongside, rc=0: 45 s wall.
tester 1802-rimbody       "bash '$T/i1802_check.sh'"
# turnaus#1782: a flagged solve within its sigma of a ring wire AND a wedge wire (a corner)
# offered only the nearest wire's alternative -- live on 2b56b48 a thrown S19 published T3
# flagged "T3 or S3", 0.6 mm from the treble wire and 1.8 mm from the 3/19 wire. The flag now
# offers the corner's three other cells by the solve's own covariance, an unused camera's clear
# reading of one first; the published score never moves (OD_CORNER_FLAG=nearest restores #1556's
# one alternative). The pure half: one compile of the tree plus three of a mutated scratch copy
# of score_processing.hpp (the threshold, the promotion, the diagonal), each predicted to turn
# exactly one named set of assertions red. No detector binary. MEASURED 2026-10-11 on the
# 4-core box at load ~15, rc=0: 50 s wall.
tester 1782-corner        "bash '$T/i1782_check.sh'"
# turnaus#1815: on the first two real sessions (casual boards 17 and 20, 820 darts) 340 of 396
# flagged darts stood as published. The flag (K = 0.7 by default from 2026-10-13, 0.6 since #1874;
# OD_FLAG_SIGMAS=<K>, 0 < K < 1, moves it; OD_FLAG_SIGMAS=off restores #1556's 1.0) keeps a
# geometric flag only within K of the solve's own across-wire sigmas of the wire; the rest
# publish clear at 0.9 and say what #1556's 1.0 would have offered; no score moves. The pure
# half: the 14 session darts a marker corrected through a flag and the bakeoff's 5 wrong
# flagged darts (all kept at 0.7), 9 flags that stood (cleared), one compile of the tree plus
# four of a mutated scratch copy of score_processing.hpp (the fourth puts the default back to 1.0), each predicted to turn exactly one
# named set red. No detector binary; OD_SKIP_BUILD changes nothing about it. MEASURED
# 2026-10-11 on the 4-core box at load ~20 with a bakeoff alongside, rc=0: 59 s wall.
tester 1815-flagsigmas    "bash '$T/i1815_check.sh'"
# turnaus#1779: a geometric publish from fewer lines than cameras names, at INFO, each camera
# that offered no line and its exclusion, in the words the DEGRADED story ends on ("LINES: 2
# of 3 cameras' lines solved this dart (cam 2: no usable axis: not a shaft: ...)"); nothing
# on a three-line solve or a refusal. Pure: the tree and three predicted mutations of a
# scratch copy of entry_intersection.hpp, four compiles and no footage or build/. MEASURED
# 2026-10-11 on the 4-core box at load 12-14 beside another agent's work, rc=0: 104 s.
tester 1779-lines         "bash '$T/i1779_check.sh'"
# #1627: with #1605's budget and #1618's alignment on (the default since #1631), rig-20260922's visit-7
# takeout lost its motion event to a camera-3 blip while it settled (case STABILIZING went
# to IDLE on a spike), and v8.1's own window then read the fall as the takeout and baked
# its T1 into the clean reference. A spike while an event settles now keeps the event;
# OD_SETTLE_SPIKE=discard restores the old line. Three whole-clip rig-20260922 dev replays:
# pinned, repaired (the default), and both #1631 pins (OD_LOOK_BUDGET=12 OD_SEEK_ALIGN=off),
# each with #1662's motion switches pinned off (OD_SETTLE_EXPOSURE=off OD_TAKEOUT_REREPORT=off).
# Three whole-clip replays. MEASURED 2026-09-28 on the 4-core box at load ~5-6 (#1662): 685 s, inside the 1500 given (1618-thirdcam's allowance).
# MEASURED again 2026-09-29 (#1627, fork main ef06bac): PASS 741 s at load ~5-10. Mutation proof:
# OD_SETTLE_SPIKE=discard testers/run_all.sh 1627-takeout (the tester forwards that one variable)
# is red in 617 s with B's four checks failing and v8.1 UNDETECTED; see i1627_inside.sh.
tester 1627-takeout       "bash '$T/i1627_run.sh'"
slow 1500
# #1646: on rig-20260922's opening, camera 3's automatic exposure is still walking back
# when a takeout's motion event settles, so the takeout's window reads a third of its
# board as changed and publishes a phantom, and the next arrival's window reads the
# exposure recovering as the takeout and bakes that dart (v2.1's 12, v3.1's 20) into the
# clean reference. The exposure hold (the default since #1662; OD_SETTLE_EXPOSURE=off is
# the pin) makes the event wait for every camera's board level to settle. Two narrowed
# replays of the opening window, visits 1-3 only (780 cycles), both pinned and the hold
# alone (#1648's rule pinned off), the same two configurations as before #1662: measured 265 s for the pair at load ~3
# (2026-09-27); slow 900 is headroom for a loaded box.
tester 1646-exposure      "bash '$T/i1646_run.sh'"
slow 900
# #1648's rule as arithmetic: readsAsReReportedDeparture on window 2's own numbers. A compile.
tester 1648-departure     "bash '$T/unit_check.sh' 1648"
# #1648: under the hold, visit 1's takeout on rig-20260922's opening cannot reconcile,
# because the calibration reference holds the parked 8 and cameras 2 and 3 fall by less
# than a dart. The takeout re-report rule (the default since #1662; OD_TAKEOUT_REREPORT=off
# is the pin) lets a camera whose only new tip is a #1535 re-report, and whose cumulative
# figure fell, vote CLEAN. Two narrowed replays (900 cycles), hold alone (the rule pinned)
# and hold with the rule (the default): measured 213 s for the pair at load
# ~4.5 (2026-09-27); slow 900 is headroom for a loaded box.
tester 1648-takeout       "bash '$T/i1648_run.sh'"
slow 900
# #1650: case COOLDOWN drops a spike on the cycle its clock runs out, and rig-20260918 dev
# v6.3's splash is one cycle long. Under the hold the 7's event ends six cycles later, which
# at a whole-clip cycle rate lines the cooldown's last cycle up with the 2's splash.
# OD_COOLDOWN_EXPIRY=spike (opt-in) starts the event there. Three narrowed replays (1620
# cycles) on OD_MOTION_CLOCK=capture OD_COOLDOWN_MS=900, so the alignment does not depend
# on load: both #1662 pins, hold (#1648's rule pinned off), hold + the switch -- the same
# three configurations as before #1662, when the hold was opt-in. Measured 391 s for the row at load 6-9
# (2026-09-27); slow 1200 is headroom for a loaded box.
tester 1650-cooldown      "bash '$T/i1650_run.sh'"
slow 1200
# #1560: the lens, measured from the same two fixtures and the same calibration windows
# #1551 pinned -- one pixel-space radial constant per camera, fitted to the bow of the
# twenty wedge wires off their own chords, and f from the four rings' perspective.
# src/detector/geometry/calibration/lens_census.hpp carries the measurement and the
# verdict; these two rows are what holds them. Neither costs footage.
#
# 1560-lenscheck is the header's own math: the control (chords distorted at a known k1
# recover it), the mutation (undistorted chords read zero), THE TRAP as an executable
# statement (a chord through the distortion centre reads zero bow at any kappa, so a
# centred board bounds nothing and the census must say so), and the arithmetic the
# recorded verdict rests on -- so editing a constant in that header without editing the
# sentence beside it is a red build. A compile and milliseconds.
tester 1560-lenscheck     "bash '$T/unit_check.sh' 1560"
# 1560-lensmodel is the half of the census that CANNOT live in a header, because it is
# the instrument's own solver: the full Gauss-Newton camera fit recovering a planted k1,
# and the rings-only focal-length fit recovering a planted f at 430 and at 725 -- with
# its mutation, an ORTHOGRAPHIC board whose perspective term is removed, which must come
# back "not resolved", because a scale is not a focal length. Stdlib python only, no
# footage, no network, no build; the same file with --frames re-takes the measurement.
#
# It goes through i1560_check.sh rather than calling python straight from here, and the
# reason is a red row rather than a preference. This line was
# `python3 '$T/i1560_k1_census.py' --synthetic`, which is a HOST command -- and the box
# that runs this suite has no host python3, so the Windows Store stub answered "Python
# ei loytynyt" and the row failed rc=49 in one second, every time, on the only working
# environment. $OD_IMAGE carries python 3.11, and the census file is stdlib only, so
# the fix is where to run it and not what to run. The rule the next row should
# inherit: a tester may assume the IMAGE has an interpreter and may never assume the
# HOST has one. The host python3 calls in i1510p2_run.sh and its siblings are not a
# counter-example -- they are command substitutions computing a wall time, so the stub
# costs them an empty field and not a failure, which is exactly why this was invisible.
# 1532-guard WAS one, measured rc=49 on this box 2026-09-25 while proving these two rows
# green; #1588 moved it into the image the same way (i1532_check.sh).
# MEASURED 2026-09-25 on this box, #1341's rule: 91, 92, 93, 95, 96 and 97 s over six
# runs through run_all.sh, and 99 s standalone, against the 1200 s default. The spread
# rather than the best of them, because one number cannot tell a reader whether a slow
# run is the box or a bug. It is the container's python 3.11 doing the arithmetic the
# host's 3.14 did in 87, plus the container start; no `slow` line, 1200 being twelve
# times the worst of them.
tester 1560-lensmodel     "bash '$T/i1560_check.sh'"
# #1505: a dart outside the board was published as a score, and WHY is measured before
# anything is changed. Both of rig-20260918's thrown misses came to rest OUT OF THE
# BOARD PLANE, so one physical tip projects to a different board radius from every
# camera (215 mm on the surround from camera 1, 150 mm INSIDE the board from camera 3,
# for one dart); the radial ruler's edge is refuted as the mechanism (bloom is 2-4 mm,
# the errors are 20-51 mm). The repair anybody would reach for -- let the camera that
# measured the dart on the surround vote its MISS -- was measured on the real binary
# and REFUSED: the same run that repaired visit 6's phantom flipped visit 3's CORRECT
# S7 to MISS off a flight artifact 3% away in radius from the honest witness.
# OD_SURROUND=votes pins the refused repair (i1492's shape) so the refusal stays
# re-measurable; the harness holds the tree's rule, the pin, and the measurement.
# MEASURED 2026-09-23 on this box: see the recorded line in the pull request.
# turnaus#1863: the edge probe winds the motion clock and the row pins OD_MOTION_CLOCK=capture,
# asserting the clock was wound. Measured 2026-10-14 on a quiet box: 21 darts, identical CAM,
# VOTE and VISITEND lines cycle for cycle on either clock. On that box the row was ALREADY RED
# at f8e0d3b, before and after alike: visit 6's first dart publishes MISS@0.50 where the claim
# expects the knowingly kept on-board single -- reported in #1863, not tuned.
tester 1505-surround      "bash '$T/i1505_run.sh'"

# #1535: a camera that re-reports a pixel it already reported this visit is not a
# second witness. rig-20260918 visit 4's off-board third dart earned S20@0.9 because
# camera 2's "new" tip was the PREVIOUS dart's tip -- 2.2 px from where it had already
# reported it, the fresh diff's real change 82 px away -- and camera 3's parallax
# projection agreed with the ghost (#1505's measurement; the vote-side repair was
# measured there and REFUSED). isAReReportOfAnEarlierTip (pure, inline,
# dart_processing.hpp, census in its docblock) makes that camera abstain for the new
# dart, so two witnesses cannot form; OD_TIP_IDENTITY=off restores the unguarded
# machinery on one binary. The harness holds the rule to its own census and replays
# the fixture both ways through #1505's edge probe.
# turnaus#1863: the row pins OD_MOTION_CLOCK=capture beside its motion pins, asserting the
# clock was wound. docs/rig.md's #1688 paragraph had this row's capture-clock probe finding
# "no darts": it ran on a clock nothing wound. Wound, it finds the same 19 darts on either
# clock, vote for vote and cycle for cycle (2026-10-14).
tester 1535-rereport      "bash '$T/i1535_run.sh'"

# #1336: a CAP_PROP_FOURCC read-back that cannot name a wire format does not reject a
# camera from --autocams. Measured on the rig 2026-09-24: all three board cameras --
# which stream MJPG 1280x720@30, the rig fixtures are recorded off them -- read back
# 0x00000016 (OpenCV's own RGB conversion target on MSMF) and every one was rejected.
# judgeProbedFormat now keeps a camera on an uninformative read (0, or an unprintable
# code) and warns; only a NAMED non-MJPG format rejects, the bus-bandwidth reason
# standing. Admission stays with board_look (#1318).
tester 1336-probe-admission "bash '$T/unit_check.sh' 1336"

# #1486: an anchor a camera did not measure itself. `chooseScore` needs TWO cameras that
# measured a wedge before a dart can publish at 0.9, and one branch of orientation_processing
# ever set `anchored` -- so 0.9 had never been published on either fixture. This derives the
# missing anchors from a dart every camera saw: an anchored camera says which WEDGE, an
# unanchored one says which of its own wire slots, and the difference is the rotation between
# the two rings. Three phases: the decisions compiled from the pure header, five planted
# mutations of that header which the check must catch, and the detector twice on ONE binary
# (OD_ANCHOR=own is the pre-#1486 rule). Judged on the shipped mocks, because they are the
# only footage here where any camera anchors itself at all -- the rig anchors none, and what
# this tester asks of the rig is that nothing was derived there.
# MEASURED 2026-09-21 on the 4-core box, to completion, rc=0: wall 109.4 s at
# host_busy_pct=37.9 and load_at_end=2.10, and 104.2 s at host_busy_pct=37.0 on the run
# before it. Three detector runs and seven compiles; well inside the default 1200, so it
# takes no `slow`.
#
# The five plants, measured on the same run: trusts-a-contradiction turns 4 of 25
# assertions red, believes-one-dart 1, ignores-the-residual 2, loses-the-sign 3 and
# drops-the-fraction 9. Each flips its own half and none of them is caught by everything,
# which is what says the assertions are load-bearing rather than decorative.
# #1679 (2026-09-29): #1629's number reader anchors every camera of both fixtures, so there
# is nothing left to derive. "exactly one camera anchored", "a camera derived an anchor",
# "OD_ANCHOR=own publishes fewer 0.9s" and the rig's source-less branch are retired; phases
# 1 and 2 (same five plant counts) and the 0.9 and falsifier checks are kept. MEASURED
# 2026-09-29 on the 4-core box, to completion, rc=0: wall 366.2 s at host_busy_pct=89.7,
# load 5.8 at start and 10.6 at end (#1677's replays alongside) -- a ceiling, inside 1200.
tester 1486-anchor        "bash '$T/i1486_run.sh'"
# #1389: the census half runs INSIDE $OD_IMAGE since #1607, for the same reason as
# 1437-fixture's: it was a host python3, and the box that runs the suite has none.
tester 1389-floor         "bash '$T/i1389_run.sh'"
tester 1317-partial       "bash '$T/i1317_run.sh'"
tester 1330-ownership     "bash '$T/i1330_run.sh'"
tester 899-recover        "bash '$T/i899_run.sh'"
# Six labels ran something and threw its verdict away until #1479 -- the four immediately
# below, plus 1276-control and 1257-control further down. The five *-control.sh scripts
# ended on `echo "PROGRAM_RC=$?"` and the announce phase on `echo "PHASES_DONE"`, and an
# echo returns 0 whatever it printed, so not one of them could go red however the detector
# died. That is #1412's defect in the directories #1412 did not sweep. Each now exits on
# what it measured and says in its own first lines what that status carries: the detector's
# own for a control, which asserts nothing about what was scored; the count of #1274's own
# three musts for the announce phase, which already stated them in prose.
tester 1274-announce      "bash '$T/i1274_run.sh' announce '$T/phases1274/1274-announce.sh'"
# #1295 is the other half of #1274's rule -- an announcement must not precede the socket --
# reached by the other cause: a board that CAN see and whose listen() fails anyway. It runs
# beside #1274's because the two share a path and a harness shape, and it is the cheaper of
# the two: two starts rather than three, and no blind-camera phase.
# MEASURED 2026-09-20 on the 4-core box: see the pull request for the wall time and the load.
tester 1295-socket        "bash '$T/i1295_run.sh'"
# #1473 is the case #1295 turned out not to cover: not another program on 13520 but
# another BOARD, which httplib's SO_REUSEPORT lets bind alongside the first with nothing
# failing and nothing logged. It runs beside #1295's because its positive control IS
# #1295's refusal -- the two decisions share one path and must not drift apart -- and it
# starts up to two detectors at once, which is why it is the hungrier of the two.
# MEASURED 2026-09-20 on the 4-core box: see the pull request for the wall time and the load.
tester 1473-lock          "bash '$T/i1473_run.sh'"
tester 1249-control       "bash '$T/i1249_run.sh' '$T/i1249_control.sh'"
tester 1258-control       "bash '$T/i1258_run.sh' '$T/i1258_control.sh'"
tester 1259-control       "bash '$T/i1259_run.sh' '$T/i1259_control.sh'"
tester 1259-pairing       "bash '$T/i1259_check.sh'"
tester 1305-update       "bash '$T/i1305_run.sh'"
tester 1305-manifest     "bash '$T/i1305_check.sh'"
# #1408 is the writing half of the same path and needs no container and no build: openssl,
# a throwaway key and the script release.yml really calls. It sits here beside the reading
# half rather than with the pure checks, because what it is about is the pair.
tester 1408-signing      "bash '$T/i1408_sign_check.sh'"
# #1531 is the reading half held to ONE corpus, on whichever arm the machine has. Here it
# is the hand-written p256_verify.hpp; the same committed corpus and the same check program
# are compiled with cl.exe and run against CNG by a step in .github/workflows/release.yml,
# on pull requests as well as tags, because the corpus carries its own throwaway anchor and
# needs no secret. It starts no detector and touches no network: one compile of
# manifest.hpp plus five more for the plants, thirteen verifications apiece.
# MEASURED 2026-09-23 on the 4-core box, to completion, rc=0: wall 38 s at load 2.4-2.9,
# so it takes no `slow` and the number is here rather than in nobody's head.
tester 1531-corpus       "bash '$T/i1531_run.sh'"
# #1532's update journey runs on a windows-2022 runner in .github/workflows/update-journey.yml
# and nowhere else. What CAN run here is its guard: that workflow publishes nothing and names
# no secret, release.yml does not run the journey, and the pull_request `paths:` filter covers
# every file src/launcher/main.cpp reaches through an #include -- so a new header is caught on
# this gate rather than by a pull request that silently skipped the check. Python, no build.
# #1588: through i1532_check.sh, which runs the same file on the same tree INSIDE $OD_IMAGE,
# because this line was a HOST `python3` and the box that runs the suite has none (the
# Store stub, rc=49) -- #1560's rule, written beside 1560-lensmodel above. The workflow
# still calls i1532_guard.py on the runner's own python; only this row moved.
# MEASURED 2026-09-25 on the 4-core WSL box at load 5.9-7.5, #1341's rule: 1, 1, 1, 1, 1
# and 3 s as run_all.sh reports the row over six runs of `run_all.sh 1532-guard`, and
# 1.3, 2.0 and 2.1 s for i1532_check.sh standalone -- nearly all of it the container
# start, the guard itself being a file read. No `slow`: 1200 is four hundred times the worst.
tester 1532-guard        "bash '$T/i1532_check.sh'"
tester 1276-control       "bash '$T/i1276_run.sh' '$T/i1276_control.sh'"
tester 1276-takeout       "bash '$T/i1276_check.sh'"
# #1841: the Contest door's 409 -- a given-up Contest released as a 401 releases it, the
# next beat at the autoscorer door with the club credential; the no-Station body kept; the
# pure body check; and a client harness the --mutate run compiles against a scratch copy.
# Three detector runs of 1100 cycles and two compiles, #1276's shape. NOT MEASURED on the
# authoring box (2026-10-13: no Docker there); predicted inside 1200 as 1276-takeout is.
tester 1841-contest-409   "bash '$T/i1841_check.sh'"
# #1849: the Pi setup machine (src/setup/) with NetworkManager and the pair call faked --
# the counter file, N = 5, GET/POST /setup, the success path and the four failure paths --
# and --pair --keep-device against an in-process stand-in for the devices door. Two
# compiles and no detector run. MEASURED 2026-10-14: 44 s wall, load 1.8.
tester 1849-setup         "bash '$T/i1849_check.sh'"
tester 1366-position      "bash '$T/i1366_run.sh'"
tester 1257-control       "bash '$T/i1257_run.sh' control '$T/i1257_control.sh'"
tester 1257-resolution    "bash '$T/i1257_run.sh' resolution '$T/i1257_resolution.sh'"
# Of the five phases under phases1247/, one computes a verdict and four record (#1412).
# 1188-subscribers runs check_subscribers.py, which exits 0 when every check held and 1
# when one did not -- until #1412 the phase script ended on `echo "CHECK_RC=$?"`, so the
# container exited 0 whatever the check said and this label could not go red. The other
# four run the detector through a situation and leave a transcript for a reader; they
# assert nothing, so a PASS beside them means "it ran to the end" and not "it held". Each
# says so in its own first lines, including what its exit status does and does not carry.
tester 1188-subscribers   "bash '$T/i1247_run.sh' subscribers '$T/phases1247/1188-subscribers.sh' /runs"
tester 822-unreachable    "NET=bridge bash '$T/i1247_run.sh' unreachable '$T/phases1247/822-unreachable.sh' /run822"
tester 892-control        "bash '$T/i1247_run.sh' control '$T/phases1247/892-control.sh' /run892"
tester 895-blind          "bash '$T/i1247_run.sh' blind '$T/phases1247/895-blind.sh' /run895"
tester 895-dark           "bash '$T/i1247_run.sh' dark '$T/phases1247/895-dark.sh' /run895"
# The five phases under phases891/ all assert (#1463). Until then each ended on whatever
# command happened to be last -- a `grep -o "[i803]..."` for the cycle-budget line, or for
# horizon a transcript printout -- so a label went red on a missing log line and on nothing
# the phase was about. No tester, harness or document reads their transcripts, so none is a
# recorder: each now ends on a verdict about its own outcome (contest: both bindings held and
# every dart at the Casual door; givenup and givenup-nobeat: the evening given up, forgotten
# and not rejoined, the nobeat one learning it from a refused dart; unreachable: the evening's
# darts spooled and delivered into it; horizon: only the one fresh, still-owed record
# delivered) and says in its own first lines exactly what its exit status carries.
tester 891-contest        "bash '$T/i891_run.sh' contest '$T/phases891/contest.sh'"
tester 891-horizon        "bash '$T/i891_run.sh' horizon '$T/phases891/horizon.sh'"
tester 891-givenup        "bash '$T/i891_run.sh' givenup '$T/phases891/givenup.sh'"
tester 891-givenup-nobeat "bash '$T/i891_run.sh' givenup-nobeat '$T/phases891/givenup-nobeat.sh'"
tester 891-unreachable    "bash '$T/i891_run.sh' unreachable '$T/phases891/unreachable.sh'"
tester 1282-footage       "bash '$T/i1282_run.sh'"
tester 1303-launcher      "bash '$T/i1303_check.sh'"
tester 1306-install      "bash '$T/i1306_check.sh'"
# #1797: the detector stops itself at 06:00 local with an ending of its own, the launcher
# looks for an update after it and starts the detector again. Two pure checks and a
# re-carry against a real stub in one container, each mutation proof inside the harness
# (--mutate-clock, --mutate-ending); no detector binary, so OD_SKIP_BUILD changes nothing.
tester 1797-scheduled     "bash '$T/i1797_check.sh'"
# turnaus#1885: and it is armed from the moment the PROGRAM started, not from the end of
# calibration, so a board still calibrating at 06:00 stops at its first poll after it. The
# dev binary on rig-20260918 twice, bounded, under an injected clock (06:00 minus 1 s, and
# 06:00:01 as the control), so the answer does not depend on the hour; --mutate-arming
# (the old arming, on a copy of the tree) is the proof it is a guard. Needs build/.
tester 1885-armed-at-start "bash '$T/i1885_check.sh'"
# #1796: a Pi updates through the launcher. The launcher CMake builds for Linux, driven in
# /var/lib/opendartboard's shape with a tar.gz artefact and a served manifest: a first boot
# that MAY check and starts the deb's detector, an install, a release that exits at once
# rolled back inside one launcher run, a scheduled stop followed by one look and one
# restart, the platform path pure (unit_check.sh 1796) and compiled both ways; the mutation
# (--mutate, the suffix dropped) inside the harness. Needs loopback, no detector binary;
# OD_SKIP_BUILD changes nothing about it beyond build/_deps.
tester 1796-pi-launcher   "bash '$T/i1796_check.sh'"
# turnaus#1900: the artefact fetch is a bounded series (three attempts, 5 s then 15 s,
# Retry-After honoured; 404 and a digest mismatch not retried) and a board waits up to 30 s
# for timesyncd's flag before a look. The launcher's own fetch against a scripted server
# whose access log counts the requests, the clock wait over a directory of the check's own,
# three mutation proofs inside the harness. --network none, no detector binary; needs
# build/_deps. MEASURED 2026-10-20 on the 4-core box at load 4-6: 115-144 s wall, rc=0 --
# 20 s of it the one scenario that waits on the real clock.
tester 1900-retry         "bash '$T/i1900_check.sh'"
# turnaus#2097: the launcher's own fetch follows a redirect of GitHub's current shape (a
# signed Azure query on release-assets) to ANOTHER host, whose server refuses a foreign Host
# and a changed query, and gets the bytes whole; the mutation (redirects not followed) inside
# the harness. --network none, no detector binary; needs build/_deps.
tester 2097-github-redirect "bash '$T/i2097_check.sh'"
tester 1334-networkless   "bash '$T/i1334_run.sh'"
# #1383: a blind board given a cycle budget ends, and a blind board says so where a
# supervisor can read it. Six detector runs on #892's blind fixture and the shipped
# mocks, each half measured against the SAME binary with OD_BLIND_RUN=unbounded -- what
# this tree did before -- so no phase is a claim about a build. It asserts #895's vigil
# is intact first and ends a blind run only where one was handed a number. MEASURED
# 2026-09-20 on the 4-core box: see the label's own line; it needs no `slow`.
tester 1383-blind-end     "bash '$T/i1383_run.sh'"
# #1334's other half measures what systemd does with templates/*.service.template, so it
# needs a live manager and a live journal where everything here runs in a container with
# no init. It is deliberately outside this list and carries a marker saying so.
# #1388: added at the end rather than beside 899-recover, which is the lifecycle it
# extends, because it builds a second binary from a scratch copy of the tree and takes
# several minutes -- 1317-asan's reason, and it belongs in 1317-asan's half of the list.
tester 1388-budget        "bash '$T/i1388_run.sh'"
# Last, because it builds a second binary under AddressSanitizer and takes longer than
# everything above it together.
tester 1317-asan          "bash '$T/i1317_run.sh' '$T/phases1317/1317-asan.sh'"
# MEASURED 2026-09-19 on the 4-core box, to completion, rc=0: wall 601 s with
# host_busy_pct=97.0 and the load average going 3.2 -> 12.9 under it, which is to say the
# 601 s is already a busy-box number and not a quiet-box one. Two ASan builds is most of
# it: this tree's, and the base commit's for the half of #1317's question that asks what
# the OLD build did on the same footage.
#
# 2400 rather than 1200 because 1200 is the number that failed. The baseline of 2026-09-18
# reported `no answer in 1200s` -- the only red of thirty, and not a finding -- so the
# honest budget is twice the limit that was actually exceeded rather than twice the cost
# measured here. Raising it does not make a HUNG run cheap, and it is not meant to: a
# timeout bounds a run that is stuck, and this one only ever bounded a run that was slow.
slow 2400
# #1886: a Windows board asks the system not to sleep while the detector runs. The decision
# and the pin, pure; the Windows branch compiled with _WIN32 against a recording stand-in
# for SetThreadExecutionState (testers/fixtures1886/windows.h); main.cpp read for where the
# request is held; two mutation proofs inside the harness. Compiles only: no detector
# binary and no build/_deps, so OD_SKIP_BUILD changes nothing about it. MEASURED 2026-10-17
# on the 4-core box at load 5-6: 17 s wall. At the end of the list only to keep clear of
# the lines two sibling branches were adding at the same time.
tester 1886-keep-awake    "bash '$T/i1886_check.sh'"
# turnaus#1911: OD_STRAIGHT_PX (the straightness gate, 2.5 px unset) and the sigma a line
# admitted above 2.5 px carries, widened by rms / 2.5 and never counted as a second
# constraint; and the I1911 REFUSALS words. One compile of the tree plus five of a mutated
# scratch copy of shaft_axis.hpp / entry_intersection.hpp (the widening kept flat, dropped
# from weighAt, never handed to the constraint, a widened line counted twice, the default
# moved), each predicted to turn
# named assertions red; then i1911_census.py --self-test. No detector binary; needs
# build/_deps. At the end of the list for #1886's reason: two sibling branches add rows.
tester 1911-straight      "bash '$T/i1911_check.sh'"
# turnaus#1909: the sisal slide's geometry, pure, on the host (python3 alone, no build, no
# container): the radial/tangential split, the acceptance's plant (a known axis at 45 degrees
# and d = 2 moves the entry 2.0 mm radially, the way the dart travels) and the same dart end
# to end through two planted pinhole cameras; two mutation proofs (the slide's sign flipped,
# the axis oriented out of the board), each predicted to turn named checks red. OD_SISAL_MM
# is not in the detector: the census argues against it (docs/rig.md, "The sisal census").
tester 1909-sisal         "bash '$T/i1909_check.sh'"
# turnaus#1905: OD_UNDISTORT (off unset), the kept centreline straightened through #1560's
# kappa before the straightness gate and the fit, the line taken back to the distorted pixels
# as the chord of its kept ends. One compile of the tree (a rod drawn through kappa -1.1e-6 at
# the frame edge: 1.26 px raw, 0.33 px straightened, the line on the distorted chord, off
# answering the old fit field for field) plus three of a mutated scratch copy of
# shaft_axis.hpp (kappa's sign flipped, the line never transported, the default moved), each
# predicted to turn named assertions red; then i1911_census.py --self-test. Compiles only.
tester 1905-undistort     "bash '$T/i1905_check.sh'"
# turnaus#1907: OD_SHAFT_ONLY (off unset), the silhouette cut where its width steps up to the
# flight's and the tip-side shaft fitted under every gate unchanged. One compile of the tree (a
# shaft-plus-flight figure of known cut point, 120 px from the tip, bent to 5.23 px whole, cut
# within 2 px hinted, unhinted and reversed; a plain rod never cut; off answering the old fit
# field for field) plus two of a mutated scratch copy of shaft_axis.hpp (the cut taken from
# the wrong end, the default moved), each predicted to turn named assertions red; then
# i1911_census.py --self-test. Compiles only.
tester 1907-shaft-only    "bash '$T/i1907_check.sh'"
# turnaus#1908: OD_VOTE_WEIGHT=fit (off unset), the string vote weighing each reading by its
# camera's axis verdict (the I1911 REFUSALS word and residual), its ring set and its sectors R;
# the weighted winner replaces the majority's string only past the tie margin, the floor and
# the scoring-area guard. One compile of the tree (two rim-only S12 do not outvote one
# admitted D12; same, tie and floor keep the majority's choice; a MISS, an asserted 20 and a
# rim-only winner are never weighed into a publish) plus three of a mutated scratch copy of
# score_processing.hpp (weights ignored, the default moved, the rim guard removed), each
# predicted to turn named assertions red. Compiles only. Then i1908_vote_census.py
# --self-test (turnaus#1941): the live census's sentence reader and weights, a tenth of a second.
tester 1908-vote-weight   "bash '$T/i1908_check.sh'"
# turnaus#1994: OD_FUSE (off unset; `on` a tip where the camera gave no line, `all` every tip),
# a camera's placed tip as a weak point constraint in the geometric solve. One compile of the
# tree (a two-line solve pulled under half way by the third camera's tip and checked by it; a
# tip 30 mm off or off the board refused by name; one line and a tip, and two agreeing tips,
# giving an entry; one tip alone giving none; off answering today's solve) plus three of a
# mutated scratch copy of entry_intersection.hpp (weights ignored, the tip constraint dropped,
# the default moved), each predicted to turn named assertions red. Then i1994_census.py
# --self-test. Compiles only.
tester 1994-fuse          "bash '$T/i1994_check.sh'"
# turnaus#1993: OD_PLANE_DROP (off unset) and OD_PLANE_CENSUS, fresh change that agrees in the
# board plane across cameras. One compile of the tree (two pictures of one dart coincide only
# at its entry; a lobe both cameras see coincides whole; the tolerance; a camera never compared
# with itself; which figure is fitted again and when the second fit is adopted; a shaft with a
# lobe refused, then an axis without it) plus five of a mutated scratch copy of
# plane_agreement.hpp, each predicted to turn named assertions red. Then i1993_census.py
# --self-test. Compiles only; no build/ needed.
tester 1993-plane         "bash '$T/i1993_check.sh'"
# turnaus#1906: OD_FOCAL_PX (unset: the 120-degree guess), the focal length perspective
# processing's solvePnP is given, one value or a comma list per camera. One compile of the tree
# (the pin's parse refusing every malformed list whole, slot i reaching camera i, the guess past
# the list's end, the intrinsic matrix, a planted f = 690 board solved back to 388 mm) plus four
# of a mutated scratch copy of focal_pin.hpp (half a pin kept, the wrong slot, the principal
# point's axes swapped, the default moved), each predicted to turn named assertions red.
# Compiles only.
tester 1906-focal         "bash '$T/i1906_check.sh'"
# turnaus#1904: OD_EXPOSURE / OD_GAIN (unset: no property is set, the camera's own auto), the
# exposure and gain set on every capture device at open. One compile of the tree (the pins'
# parse, V4L2's 1/3 mode convention against MSMF's 0/1, mode before exposure before gain, a
# file planned nothing, the per-start line) plus seven of a mutated scratch copy of
# exposure_pin.hpp, each predicted to turn named assertions red. Compiles only. The device half
# -- a capture opened with the pin and read back -- is i1904_run.sh, run by hand on the rig.
tester 1904-exposure      "bash '$T/i1904_check.sh'"
# turnaus#1904: i1904_capture_probe.cpp opens captures through OpenCvCaptureSource with the pin
# set: over two files the no-op is said once and nothing is set, unset says nothing, a word is
# refused once. Its device half runs only where OD_PROBE_DEVICES names cameras.
tester 1904-capture       "bash '$T/i1904_run.sh'"
# turnaus#1929: somebody at the board asks it to recalibrate between legs (turnaus#1928, API
# 60.1.0), and the board does it by stopping with exit 61 and starting again. Pure half:
# recalibration.hpp's rule and marker and the launcher following a 61 with another start and
# no update look, then four mutated scratch copies of src/ each predicted red by name (round
# in hand, Moved, an answered reference, endingOf). Board half: build/opendartboard on the
# mocks against the stub's two recalibration addresses -- refused mid-leg, accepted after the
# takeout and confirmed once, exit 61, started again by the harness: afresh under
# --reuse-calibration, CALIBRATING then READY with the camera report, BEFORE and AFTER per
# camera, no repeat while the stub lists the answered request again; Moved refused.
# MEASURED 2026-10-27 on the 4-core box (load 3.8), rc=0: 154 s wall; 25 pure lines, four
# mutations red as predicted, 43 board checks.
tester 1929-recalibrate   "bash '$T/i1929_check.sh'"
# turnaus#2092: a board waits for its cameras to settle (OD_SETTLE_MS, default 10000) before it
# takes the picture it calibrates from. One compile of the tree on synthetic pictures and a
# synthetic 33 ms clock (a steady camera settles on its first 15 frames, a camera ramping its
# exposure or its white balance is waited for, the limit holds, a dark camera pauses, the
# --reuse-calibration and video-file starts do not wait; turnaus#2099: a steady picture saturated
# on every colour is not settled) plus eight of a mutated scratch copy of camera_settle.hpp,
# each predicted to turn named assertions red. Compiles only.
# MEASURED 2026-12-10 on the 4-core box (load ~1.4), rc=0, 56 s.
tester 2092-settle        "bash '$T/i2092_check.sh'"
# turnaus#2096: the board sends why each camera failed to calibrate and how its start went.
# Pure half: the census of every recordCameraFault call in geometry_calibration.cpp (six, each
# mapped to an approved reason), board_look's sentences, first-wins and rescue, the exact beat
# bytes and the ULID, twice (once under OD_LOOK=frame), plus six mutated scratch copies each
# predicted red (testers/i2096_mutations.py). Wire half: build/opendartboard against the stub,
# four starts -- NOT_ATTEMPTED, MEASURED, REUSED and one answering a recalibration request.
tester 2096-start         "bash '$T/i2096_check.sh'"

# ---- which of them this run is about ---------------------------------------------------
WANTED=("$@")
chosen() {
  [ ${#WANTED[@]} -eq 0 ] && return 0
  local w
  for w in "${WANTED[@]}"; do
    case "$1" in *"$w"*) return 0 ;; esac
  done
  return 1
}

PICK=()
for i in "${!LABELS[@]}"; do
  chosen "${LABELS[$i]}" && PICK+=("$i")
done
if [ ${#PICK[@]} -eq 0 ]; then
  echo "run_all: nothing matches ${WANTED[*]}; the labels are: ${LABELS[*]}" >&2
  exit 2
fi

mkdir -p "$LOGS"
echo "tree:    $OD_TREE_ROOT"
echo "runs:    $OD_RUNS_BASE"
echo "logs:    $LOGS"
echo "testers: ${#PICK[@]} of ${#LABELS[@]}"

# ---- the binary every tester below measures --------------------------------------------
if [ "${OD_SKIP_BUILD:-0}" = "1" ]; then
  echo "build:   skipped (OD_SKIP_BUILD=1); measuring whatever is in build/"
else
  echo "build:   $OD_TREE_ROOT/build/opendartboard, with the dev defines"
  if ! od_run build --cpus=4 -e HOME=/root \
      -v "$OD_TREE_ROOT":/app -w /app "$OD_IMAGE" bash -c '
        cmake -S /app -B /app/build -DCMAKE_PREFIX_PATH=/usr/local \
          -DCMAKE_CXX_FLAGS="-DDEBUG_SEEK_VIDEO -DDEBUG_VIA_VIDEO_INPUT" \
          -DAPP_VERSION=0.0.0-dev &&
        cmake --build /app/build -- -j4 --no-print-directory' > "$LOGS/build.log" 2>&1; then
    tail -20 "$LOGS/build.log"
    echo "run_all: the build failed; nothing below it would be measuring this tree" >&2
    exit 2
  fi
fi
echo

# #1341: run_all is the last thing still alive when a tester is killed outright, so it
# sweeps this tree's containers on the way out, whichever way it goes out. Installed here
# rather than at the top because the build above runs under od_run's own traps.
trap 'od_sweep; trap - TERM; trap - EXIT; kill -TERM $$' TERM
trap 'od_sweep; trap - INT;  trap - EXIT; kill -INT  $$' INT
trap 'od_sweep' EXIT

FAILED=()
PASSED=0
SUITE0=$(date +%s)
for i in "${PICK[@]}"; do
  label="${LABELS[$i]}"
  log="$LOGS/$label.log"
  printf '%-22s ' "$label"
  t0=$(date +%s)
  timeout "${LIMITS[$i]}" bash -c "${CMDS[$i]}" > "$log" 2>&1
  rc=$?
  t1=$(date +%s)
  took=$((t1 - t0))
  # #1341: a harness reaps its own container however it dies short of SIGKILL, and this is
  # what catches the SIGKILL. It is also the only place a leak is REPORTED rather than
  # merely prevented, which matters: a container quietly reaped is a fault nobody learns
  # about, and this one was met twice by hand before anybody wrote it down.
  leaked="$(od_sweep)"
  if [ "$rc" = 0 ]; then
    printf 'PASS  %4ds\n' "$took"
    PASSED=$((PASSED + 1))
  else
    if [ "$rc" = 124 ]; then
      printf 'FAIL  %4ds  (no answer in %ss)  %s\n' "$took" "${LIMITS[$i]}" "$log"
    else
      printf 'FAIL  %4ds  (rc=%s)  %s\n' "$took" "$rc" "$log"
    fi
    # The tester said why, in its own words. Show the first few so the gate is readable
    # without opening a file.
    grep -E '^FAIL |^\[ERROR\]' "$log" | head -4 | sed 's/^/                       | /'
    FAILED+=("$label")
  fi
  if [ -n "$leaked" ]; then
    printf '%s\n' "$leaked" >> "$log"
    printf '%s\n' "$leaked" | sed 's/^/                       | /'
  fi
done
SUITE1=$(date +%s)

echo
echo "$PASSED passed, ${#FAILED[@]} failed in $(( (SUITE1 - SUITE0) / 60 ))m$(( (SUITE1 - SUITE0) % 60 ))s"
if [ ${#FAILED[@]} -ne 0 ]; then
  echo "FAILED: ${FAILED[*]}"
  exit 1
fi
echo "every tester green"
