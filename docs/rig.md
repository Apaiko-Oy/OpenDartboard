# The deployment rig, as measured

The hardware facts constants depend on, each with its source and date. A constant in
code that encodes a rig fact should cite this page; a fact here that stops being true
gets corrected in place with a note, the way the ground-truth files do.

## Cameras

**Three OmniVision OV9732 modules** — stated by the maintainer, 2026-09-24 (recorded
on turnaus#1513). Datasheet facts that follow from the model, not yet verified on
these units:

- 1/4-inch CMOS, native **1280x720**, 1.0 MP. The rig captures at native resolution,
  so there is no crop or scale between sensor and image: pixel (u,v) is photosite
  (u,v), and the square-pixel assumption is datasheet-backed (**3.0 um** pitch,
  f_px = f_mm / 0.003).
- **Rolling shutter.** Irrelevant to static wire/ring measurement; relevant to any
  future claim about a dart in flight.
- Streams **MJPG 1280x720 @ 30 fps**; three at once on one bus, which is only
  reachable compressed — measured by #1319/#1336 (55.3 MB/s would be needed raw for
  a single camera).

**The lens is not identified exactly, but the market and the footage bound it**
(web survey + arithmetic, 2026-09-24, turnaus#1513). OV9732 USB modules ship
overwhelmingly in two lens variants: **72 degrees** (3.6 mm, f/2.4, 2G2P) and
**100 degrees** ("no deformity", low-distortion wide). The 72-degree variant is
excluded by footage already: f = 3.6 mm / 3.0 um = 1200 px would draw the doubles
ring at ~680 px radius from ~300 mm standoff, and the fixtures measure the whole
board at 194–250 px. So the rig's lens is a wide variant — f roughly 400–600 px —
and `perspective_processing.cpp`'s hard-coded 120-degree diagonal (f ≈ 424 px) is
plausibly near rather than wildly wrong. The listed "no deformity" claim, if this
is that variant, also predicts a small k1. turnaus#1560 is the footage census that
measures f and k1 per camera and settles it; a lens-barrel marking, if ever read,
corroborates for free.

**Measured, 2026-09-25 (turnaus#1560):** the radial term is real, small and the same
on every camera — **kappa = −2.45e-7 ± 0.83e-7 px⁻²** pooled over six camera-fixture
pairs at χ² 1.49 on 5 degrees of freedom, which is k1 = −0.044 ± 0.015 at f = 424 px
or −0.117 ± 0.040 at f = 690. The "no deformity" prediction above holds. **The focal
length is measured on one camera only** — rig-20260922 camera 2, the only ring
extraction clean enough to bound it, at both calibration windows: **f = 690 px, a 94°
diagonal**, ring residual 1.6 mm against that camera's own 1.1 mm extraction scatter.
The other eight camera-windows answer "not resolved" by name. So the 400–600 px
expectation above was low and the 120°/424 px in `perspective_processing.cpp` is
further off than "plausibly near" — **but one camera is one camera**, that constant is
deliberately unchanged, and flipping it is its own decision with its own evidence. The
census, the per-camera table and the verdict are in
`src/detector/geometry/calibration/lens_census.hpp`; the instrument is
`testers/i1560_k1_census.py`.

**On Windows/MSMF the FOURCC read-back is 0x00000016** (`MFVideoFormat_RGB32`'s
Data1) on all three cameras — OpenCV's own conversion target, not anything the
camera transmits. A format read there can never refuse a camera (#1336).

## Geometry

- Standoff **~300 mm** from the board, three cameras — `bull_processing.hpp`'s
  #1340 census. **Disputed, 2026-09-25 (turnaus#1560), and the dispute is worth
  understanding before anybody uses either number.** 300 mm is not a tape measure: it
  is the imaged board radius divided by an *assumed* f of 424 px. #1560 measured f on
  one camera at 690 px, and the same imaged board at 690 px stands **388 mm** off.
  The two cannot both be true and neither has been checked against the room. A tape
  measure would settle it in a minute and would also settle #1560's f, because the
  board's millimetres are known: they are the same measurement twice.
- Live orientation anchors as of 2026-09-19: `OD_CAMERA_WEDGES="9,4,3"` in `--cams`
  order. The middle camera sits on the 13/4 boundary; if it disagrees with its
  neighbours by one wedge, flip to 13.
- **The rig changed after `mocks/rig-20260918` was recorded** (maintainer,
  2026-09-19): that fixture stays valid for mechanisms and board-relative
  thresholds, but per-camera facts — anchors, calibration — must be re-read from
  the live setup.
- Camera 1 on the current setup sits near the admission threshold: twenty-fold wire
  coherence measured at 0.578 against the 0.60 gate on `mocks/rig-20260922`
  replays, admitting on some runs and not others (turnaus#1551).
  **Corrected 2026-09-25 (turnaus#1605):** it is not near a threshold. #1551 showed the
  flip was the calibration window, and #1605 found what is in that window: visit 1's
  16 stands with its barrel through camera 1's bull from f64 until the pull at
  f203-241, so the bull stage reads a half-bull 13-14 px off centre. On a clear board
  the same camera calibrates on every look (R=0.87 at the opening). A look budget
  that outlasts that dart (31 looks) was added behind `OD_LOOK_BUDGET=1605` and was not
  the default then: admitting the camera in that window cost accuracy
  (`geometry_detector.cpp`, `kFurtherLooksPastAStandingDart`).
  **Measured 2026-09-25 (turnaus#1618): that cost is the dev replay's, not the rig's.**
  A dev build (`DEBUG_SEEK_VIDEO`) seeks each file camera by 3 − 0.18·i s, frames
  90, 84 and 79 on both fixtures, and nothing re-aligns them, so every dev-window
  replay watches camera 1 six frames ahead of camera 2 and eleven ahead of camera 3.
  Once camera 1 votes, one throw is called twice. `OD_SEEK_ALIGN=1618` aligns the
  files after calibration; a release build and live cameras never seek. The
  `opening` window (`OD_SEEK_VIDEO=off`) has always been in step.
- **Both are the default since turnaus#1631.** The 31-look budget and the dev-replay
  alignment are on unless pinned off. `OD_LOOK_BUDGET=12` restores #1445's twelve looks
  (`geometry_detector.cpp`, `furtherLookBudget`), and `OD_SEEK_ALIGN=off` restores the
  staggered dev replay (`scorer.cpp`, `seekAlignIsOn`). The old opt-in words `1605` and
  `1618` are still accepted and mean the default. Each pin logs a warning when it is
  set. `OD_SEEK_ALIGN` only reaches a dev build that seeks file cameras: a release
  build and live cameras never seek, so it changes what the replays measure and not
  what a board does live. With both on, #1627's census read 68/84 (81.0%) across the
  four windows, against 65..66/84 with both off. The known losses are rig-20260922 dev
  v7.2 (a lone camera-1 reading past the 3/19 wire; #1628 found no safe rule) and
  rig-20260918 dev v5.1 (the marginal dart already recorded as flipping between
  windows).
- **A camera refused on its averaged frame seals its best look (turnaus#1456).** It is
  looked at for all of #1445's twelve looks, and to 31 (the default since #1631;
  `OD_LOOK_BUDGET=12` pins twelve) only if none of the twelve passed. It then seals the look with the highest wire-fit R,
  and a tie goes to the earliest look. `OD_LOOK_SEAL=first` restores the first look
  that passed. `rig-20260918` takes no look in either window. On `rig-20260922`,
  camera 2 seals look 9 in the dev window, as before. At the opening it seals look 4
  instead of look 3. Look 3's clip wires and printed numbers disagreed by five
  wedges; look 4's agree. Because the camera is looked at to the end of the window,
  scoring at the opening starts about 45 frames later.
- **Two cameras whose lines cross shallowly on the board leave the third camera
  unchecked (turnaus#1681).** On rig-20260929, cameras 1 and 2 can cross at about 10°
  on the board. Together they place the dart only across their shared direction, so
  camera 3's line alone decides where along it the dart is, and no residual can show
  it is wrong. In window 22 camera 3's line was on another new dart (S1), and the solve
  published MISS 31 mm off the board with a chi-square of 3.3 against 9. The solve
  now states each line's **redundancy number** (`I1681CONTROL`, under
  `OD_GEO_SCORE=on`). It is the share of that line's displacement the other cameras
  can see. Below 0.1 the line is uncontrolled, and every two-line solve is
  uncontrolled by construction. `OD_SOLVE_CONTROL=on` (opt-in) sends a solve with an
  uncontrolled line **and** no placed tip within 15 mm to the vote, labelled
  DEGRADED. Measured 2026-09-29 (1555-bakeoff): 40 of 109 solves are uncontrolled, and
  the refusal fires only on rig-20260929 window 22 in both windows (MISS → D5).
  r18+r22 is unchanged at 82/86. One changed dart is not yet evidence that the refusal
  is right in general.

## Board

Winmau Blade 6. Scoring radii are `DartboardSpec`/`BoardProfile`
(`board_model.hpp`, versioned); the 450 mm the manufacturer lists is the overall
diameter, not the scoring diameter.

**The detector takes the board to be a Blade 6 (turnaus#1676, the default).** The
maintainer's decision, "force winmau6 for now", came after `rig-20260929`. On that
recording, camera 2's clip-wire finder reported four clip wires, which made it a star
camera, and its clips put the 20 at wire 9. Its printed numbers put the 20 at wire 14,
which is also where `rig-20260922` seals the same camera. A Blade 6 has no wire number
ring, so a star measurement on this board is the finder being wrong. Such a star is now
set aside (`starSetAside`), and the reader anchors the camera. A camera whose numbers do
not read is unanchored, like any other unread camera: #1486 derives it, or
`OD_CAMERA_WEDGES` states it. `BOARD RECOGNITION` says the board is "taken as the
Winmau Blade 6" (forced). When a camera's finder still reported four clips, the line is
a WARN naming that camera. A cache written before this change is corrected the same way
at start, from the reading it holds. `OD_BOARD=auto` restores the measured board (#1498,
#1501), where clip wires anchor and the reader only agrees or disagrees.

**The club's board is a Harrows since late October 2026 (turnaus#2003), and the detector
still takes it as a Blade 6.** Nothing here models a second board: the scoring radii, the
ring bands and the `BOARD RECOGNITION` sentence are the Winmau's, and that line is not
true of the club's board. What calibration assumes about colour is one key, not a board's:
a doubles and a treble ring of red and green beds, red at hue 0..20 or 160..180 and green
at 38..88, each with a saturation and a value floor of 60, the red floors lowered towards
the top of the frame (to 30 and 40). The Harrows' red is a salmon (hue 4..8, saturation
124..142 where the ring was sampled) and keys; its green keys. What did not hold on it is the floor: see
"A board whose black beds key red" below.

**A camera that key refuses is tried once more without colour (turnaus#2093, the default).**
The black-and-white fit (`grey_fit.hpp`) assumes only that the board has light and dark beds
alternating every 18 degrees, rings at a grey between them, and a dark surround. It is run on a
camera's first refusal, and its calibration is used at a match of `OD_GREY_FIT_MIN` (0.80) or
more. So a colour key that fails in the room's light no longer has to mean the camera is set aside:
see "A camera the colour method refuses" below.

## Fixtures

- `mocks/rig-20260918/` — evidence, with `GROUND-TRUTH.md` (21 throws, 2 misses).
- `mocks/rig-20260922/` — the deployment recording; starts with a parked dart
  (#1514), clean frame ≈ index 270 (~9 s), visit 1 is `8 16 miss` (corrected
  2026-09-24), footage ends mid-visit 8. Its `GROUND-TRUTH.md` carries the details.
  On the opening window (`OD_SEEK_VIDEO=off`) the calibration picture holds v1.1's 8.
  Until the first reconciled CLEAN, that picture is the clean reference, so the visit-1
  takeout falls by less than a dart on cameras 2 and 3 (#1648). The takeout re-report
  rule (default since turnaus#1662, below) lets a camera whose only new tip is a #1535
  re-report, and whose cumulative figure fell, vote CLEAN.
- `mocks/cam_*.mp4` — upstream footage, **never evidence** (#1478); see
  `mocks/DO-NOT-USE-cam_1-cam_2-cam_3.md`.
- `testers/fixtures2003/camera_{0,1,2}_background.jpg` — the club's Harrows board, empty,
  evening light, 1280x720, three stills and no footage: `cache/backgrounds/` as the board
  wrote it on 2026-11-17 at 21:12, the start that set camera 1 aside. Each is the mean of
  the thirty frames after the last look (#1605), through one JPEG encode. File 0 is the
  log's camera 1. No darts, so calibration only (turnaus#2003).
- A lit, clean, complete re-recording is wanted: turnaus#1558.

**Five mock-era testers were retired, 2026-10-13 (turnaus#1478, removed in turnaus#1941).**
`1321-reason`, `1339-denominator`, `1345-figures`, `1445-looks` and `1449-anchoring` were
deleted rather than re-pointed at the rig. Each asked its question of the shipped mocks and
could not ask it of `rig-20260918` as written: `1445-looks` keyed its falsification on the
mocks answering 3 of 3 without the retry, `1339-denominator` shrank the board in frame and
the rig has 1.07x of headroom, `1449-anchoring` and `1321-reason` built their fixture from a
measured property of the mocks' board, and `1345-figures` needed a control that refuses a
window, which the rig does not by design (#1358). Their questions were answered on the mocks,
and the rig fixture supersedes them. `i1321_dark_footage.cpp` went with `1321-reason`, its
only caller; `i1339_scaled_footage.cpp`, `i1362_broken_ring_footage.cpp` and
`i1445_look_census.cpp` stay, because other testers still compile them.

**Frame rate, measured 2026-09-27 (turnaus#1655).** Every fixture video, both rigs and
all three cameras, is constant-rate **30 fps**: the MP4 `stts` table holds a single
frame duration of 512/15360 s = **33.333 ms** for every frame (1800-1801 frames per
60 s on rig-20260918, 3601 per 120 s on rig-20260922). `testers/i1655_fps_probe.py`
reads it off the container; the image has no ffprobe. That is the rate the cameras were
recorded at (`-framerate 30`, MJPG, no dropped frames: `rig-20260918/README.md`), and
the rate the rig asks its devices for (`captureRateFloorDefault()` = 30 on Windows).

So `OD_MOTION_CLOCK=capture`, which runs the motion timers (cooldown, spike window,
safety timeout) on each frame's presentation time, advances them by the rig's real
frame period: a replay on it is the rig at 30 fps with a detector that keeps up with
every frame. Nothing outside `testers/` sets `OD_MOTION_CLOCK`, and `od_clock::mode()`
defaults to `wall`, so a board on live cameras runs its timers on wall time whatever a
tester does. (`frame_period_ms`, the `--fps` default of 15, is a different number: it
converts frame counts only under `OD_MOTION_CLOCK=cycle` and `OD_MOTION_FIX=spikewin`,
neither of which the bakeoff sets, and the capture clock never reads it.)

**Motion defaults since turnaus#1662.** Two measured motion switches are on unless
pinned off; both pins log a warning when set.

- **The exposure hold (#1646).** A settled event waits until every camera's board grey
  level is still (span under 1 grey level over 333 ms, at most 3000 ms of waiting; 10 and
  90 cycles before #1685),
  so a takeout's window is not read while a camera's automatic exposure walks back.
  `OD_SETTLE_EXPOSURE=off` pins the old settle, where quiet motion is settled whatever
  the exposure does (`motion_processing.cpp`, `exposureGateOff`).
- **The takeout re-report (#1648).** A camera whose only new tip re-reports an earlier
  dart of the visit, and whose cumulative board figure fell, votes CLEAN.
  `OD_TAKEOUT_REREPORT=off` pins the old line, where such a camera abstains and the
  board still advances (`dart_processing.cpp`, `takeoutReReportIsDeparture`).

The old opt-in words `hold` and `departure` are still accepted and mean the default.
Any value other than `off` also means the default, so a typo keeps it. On the
capture-clock bakeoff (`testers/run_all.sh 1555-bakeoff`), the default reads 82/86
(95.3%). With both pins it reads 79/86 (91.9%), the default before #1662. The gain is
rig-20260922's opening: v2.1's 12, v3.1's 20 and v5.2's 19 are gained there, and its two
phantoms are gone. The other three windows publish the same darts either way.

**The entry threshold (#1677), default since turnaus#1682.** A quiet board starts a motion event when one
camera's board changes by more than `spike_threshold`, 0.011 of that board, frame to
frame. rig-20260929 throws three darts whose splashes stay under it: v5.3 peaks at
0.0108, v11.1 at 0.0106 and v12's D14 at 0.0074. No event opens, and the next window
is the takeout's, which reconciles CLEAN, so each of those darts is lost.
`OD_SPIKE_THRESHOLD=<ratio>` lowers only that entry, in IDLE and in the two cooldown arms.
A running event keeps 0.011. At 0.006, the capture-clock bakeoff reads rig-20260929 at
18..25/36 per window, up from 16..23, with 0 undetected. r18+r22 stays at 82/86 with 0
phantoms, and every r18 and r22 run publishes the same sequence. r18 gains one empty
window per run, which the vote refuses. It was held opt-in because #1353 measured
rig-20260918's noise blips at up to 0.0088, above v12's 0.0074, so no threshold separates
them on amplitude alone; the live run below is what answered that.
`OD_SPIKE_THRESHOLD=0.011` (or `off`, or any value outside 0 < r < 0.011) pins the entry
before turnaus#1682 (`motion_processing.cpp`, `entryThreshold`).

**The lone camera (#1678), default since turnaus#1682.** The state vote's fresh-change floor, 0.10% of a
camera's board, is counted in the scoring area, while the tip is searched in the physical
board. A double-ring dart seen side-on has its tip inside the scoring area and its shaft
and flight outside it, so the floor sees only the tip. On rig-20260929, v6.2's D5 cleared
the floor only on camera 2. Camera 1 had 179 px in the scoring area against its 215 px
floor, but 1,366 px in the physical board, with a valid axis and the tip it reports for D5
one window later. The vote refused the dart, and the next window published D5 and S1 as
one dart. `OD_LONE_CAMERA=on` lets such a sub-floor camera corroborate another camera's
advance, when no voter reads CLEAN, if all of these hold:
- its physical-board figure clears the same floor;
- that figure fits a valid axis and yields a tip;
- the tip is in the scoring area;
- the tip is not a re-report.

A corroborating camera's tip and axis go to the scorer. The negative control is
rig-20260918's v4.3, a MISS with the same vote shape. Cameras 2 and 3 have 274 and 723 px
in the physical board with valid axes but 0 px in the scoring area, so it stays refused.
`OD_LONE_CENSUS=1` prints the per-camera figures (`I1678LONE`).

On the capture-clock bakeoff the rule fires once per rig-20260929 run and nowhere on
r18 or r22. Every r18 and r22 run publishes the same sequence, and r18+r22 stays at 82/86
with 0 phantoms. rig-20260929 reads 18..24/36 per window, up from 16..23. v6.2 publishes
as its own dart (S5, flagged with D5 as the alternative), and v6.3's S1 is correct. The
pool reads 118..130/158, up from 114..128. It was held opt-in because it rested on one
dart and one negative control, and the control is separated by the tip-in-scoring-area
clause alone. `OD_LONE_CAMERA=off` (any value but `on`) pins the vote before turnaus#1682
(`dart_processing.cpp`, `loneRuleOn`).

**Both together, on the forced Blade 6 (#1680).** This is main 2c33747 merged with both
switches' branch, on the capture-clock bakeoff. With both switches off, the bakeoff
reproduces main row for row: 123..139/158 pooled, 82/86 on r18+r22, and rig-20260929 at
20..28/36 (dev) and 21..29/36 (opening). With `OD_SPIKE_THRESHOLD=0.006 OD_LONE_CAMERA=on`,
the pool reads **137..149/158**. r18+r22 stays at 82/86 with 0 phantoms, and rig-20260929
reads **27..33/36** (dev) and **28..34/36** (opening), with 0 undetected. Visits 5, 6 and
11 publish all three darts, and every recovered dart is exact: v5.3 S3, v6.2 D5, v6.3 S1,
v11.1 S3 and v12.2 D14. On the Blade 6, v6.2 publishes D5 on the vote path, because the
geometry refuses it as NEAR-PARALLEL. Before #1676 it published S5. What remains of the
range is visits 7 and 12, whose misses publish nothing. The visit-order join cannot place
a dart a miss leaves out, so those visits stay short.

The lone-camera rule fires once per rig-20260929 run and never on r18 or r22. The lower
threshold opens one extra window on each rig-20260918 run and none on rig-20260922 or
rig-20260929. In that window all three cameras read CLEAN between visits, and the window
re-bases the clean reference. So r18's v6.2 is still S7, but it is published by a
different path: geometry on the opening window, the vote (NEAR-PARALLEL) on dev and pin.
Every r22 run publishes the same sequence as with both switches off.

**Both are the defaults since turnaus#1682.** The maintainer decided it on 2026-10-13 on
the live run of 2026-10-10 (same rig, build 2b56b48). With the defaults of the time, 58
darts in 20 visits, one bull opened no event at all. With `OD_SPIKE_THRESHOLD=0.006
OD_LONE_CAMERA=on`, 156 darts in 68 visits, every dart that landed inside the rim opened an
event, three in the 25 ring and one bull among them. The seven that opened nothing were
beyond the rim (#1537) or the second of a fast pair in one window. The session's two
phantoms were a takeout's arm (#1781), which the 0.011 entry would also have passed, so no
phantom came from the lower threshold. The pins: `OD_SPIKE_THRESHOLD=0.011` (or `off`)
restores the 0.011 entry and `OD_LONE_CAMERA=off` restores the vote without the lone
camera; each logs a warning when set.

The capture-clock bakeoff (`testers/i1555_run.sh`, 2026-10-14, host load 5-15 from
another checkout's PHP suite), main 96bb38b against this branch:

| fixture, window | main | defaults on |
|---|---|---|
| rig-20260918 dev / opening | 19/20, 19/20, phantoms 0 | 19/20, 19/20, phantoms 1 (0 scoring) each |
| rig-20260922 dev / opening | 21/23, 23/23 | 21/23, 23/23 |
| rig-20260929 dev | 26..30/36, undetected 1 | **30..33/36**, undetected 0 |
| rig-20260929 opening | 27..31/36, undetected 1 | **31..34/36**, undetected 0 |
| POOLED-r18+r22 | 82/86 | 82/86 |
| POOLED | 135..143/158 | **143..149/158** |

The r18 phantom is v6.1, a thrown MISS. It now opens its own window and publishes `MISS`,
which the census cannot join to the thrown MISS, so it counts as a non-scoring phantom on
each r18 run. The same window turns up in `1650-cooldown`, whose visit-6 sequences now
start with that MISS (re-baselined there). Every other mechanism that tester asserts is
unchanged.

**Board counts to the rim (#1689), default.** A camera has two board counts: the
cumulative figure that says the board is occupied, and the fresh figure that says a dart
arrived. Both were taken inside the double's outer edge. On the cameras that do not see
it side-on, a dart in the double or on the surround has only its tip there, or nothing.
Live on 2026-09-30 (v0.1.13, 39 throws), every dart inside the double published and none
at or beyond it did. D16, D15 and eight misses were each held 1-2 in the STATE VOTE.

Since #1689 both counts are taken inside the physical board (`Region::tip_mask`, the
double's ellipse scaled by 225.5/170), still as shares of the scoring area, so every
threshold keeps its units. A camera whose fresh figure clears the 0.10% floor only out to
the rim votes the arrival but offers the scorer no tip and no axis (refusal `rim only`).
Before #1689 that camera stayed, with the same refusal in other words ("no fresh figure").
So the scorer gets the evidence it got before, and the vote gets the arrival.

- `OD_BOARD_COUNT=scoring` is the pin: both counts in the scoring area, as before.
- `OD_BOARD_COUNT=rim` is kept as a measurement: counted to the rim, and a rim-only
  figure is offered to the scorer too.
- Any other value means the default. Both pins log a warning.

Measured 2026-09-30 on the capture-clock bakeoff (`testers/run_all.sh 1555-bakeoff`), one
binary for every column:

| | scoring (pin) | rim | default |
|---|---|---|---|
| rig-20260918 (2 windows) | 38/40, 0 phantoms | 38/40, 0 phantoms | 38/40, 0 phantoms |
| rig-20260922 (2 windows) | 44/46, 0 phantoms | 42/46, 0 phantoms | 44/46, 0 phantoms |
| rig-20260929 dev / opening | 20..28 / 21..29 of 36 | 26..30 / 27..31 | 26..30 / 27..31 |
| pooled | 123..139/158 | 133..141/158 | **135..143/158** |

- **Gained, in every window and in the pin run.** rig-20260929 v6 publishes S20 D5 S1, all
  exact, where the scoring count published S20 MISS (D5 refused, then D5 and S1 read as
  one figure). Its v7.1 miss publishes MISS. rig-20260918's v4.3 miss, #1678's negative
  control, publishes MISS where it published nothing. A thrown miss that publishes nothing
  is also counted correct, so r18's tally does not move.
- **Nothing else moves.** Against the pin, r18 and r22 publish the same sequences apart
  from v4.3's MISS, and no run shows a phantom. On rig-20260929 no visit publishes more
  than was thrown.
- **Why `rim` is not the default.** It loses rig-20260922 v3.2, thrown D20, in both
  windows. Window 8 (cycles 778-783) is the same window on every column. Camera 1's fresh
  figure is 0.042% of the board in the scoring area and clears the floor to the rim. Under
  `rim` its axis (981 px, 1.93 px RMS) and tip reach the scorer. Two axes then solve the
  entry at r=158.3 mm, 3.7 mm (0.74 sigma) inside the ring wire, and S20 publishes flagged
  WIRE-UNCERTAIN with D20 as the alternative. With one usable axis there is no entry, and
  the DEGRADED string vote reads camera 2's D20, which is the default's answer.
- **Not reached.** rig-20260929 v5, v11 and v12 are unchanged. No event opens for those
  darts (#1677's entry threshold), so no count can see them.

The live misses cannot be replayed. In the log, the non-side-on cameras counted 0-11 px in
the scoring area for the five misses thrown at a clean board (visits 9, 10 and 11's first).
They counted 220-648 px for the misses of visits 8, 11 (third) and 13, and those counts
are cumulative, earlier darts included. How much of each lay between the double and the rim
is not in the log. The two fixture misses that now publish had the same shape: 0 px in
the scoring area and hundreds in the physical board. A miss whose silhouette stays
outside the rim on two cameras is still held.

Two testers pin `OD_BOARD_COUNT=scoring`, because what they measure is another rule under
the counts it was measured with:
- `1648-takeout`. Counted to the rim, rig-20260922's visit-1 takeout reconciles CLEAN
  without #1648's rule: cameras 1 and 3 read CLEAN, 2 of 3. The pinned-off arm would no
  longer show what the rule is for.
- `1535-rereport`. Its wall-clock probes then carry rig-20260918 v7.3, a real 20 beside
  v7.2's 20. Camera 2's tip for it is 2 px from the tip it reported for v7.2, with its
  fresh figure 130 px away. #1535's rule therefore rules it a re-report, no camera keeps a
  tip, and it publishes MISS@0.5 where `OD_TIP_IDENTITY=off` publishes S20@0.7. That is
  #1535's rule misreading an adjacent dart, which #1689 made reachable. It was measured
  twice, and the capture-clock bakeoff does not reach v7.3.

`1358-window`'s falsification (`OD_DART_WINDOW=settle`) reads 3-4 of 6 windows wholly
empty where it asserts 5. It reads 3 with the counts pinned to the scoring area too, and
its window cycles move between runs (a wall-clock replay), so it is not this change.

**A held arrival and the working background (#1690), opt-in.** When the vote holds a board
that is not CLEAN while a camera moved up, nothing re-bases, so the refused figure stays in
that camera's next fresh figure. Live on 2026-09-30 (v0.1.13) visit 13, the miss was held
1-2 (camera 1 19,263 px, cameras 2 and 3 574 and 648), and camera 1 then read the miss and
the D7 as one figure (397 x 197 px, 31 px RMS) and published S15. `OD_HELD_REBASE=on`
re-bases every camera's working background to the held window, as an advance does (#1495),
and logs `I1690 HELD REBASE`. A hand or shadow that one camera alone saw in the settled
window is absorbed too; its leaving is then one camera's fresh figure, which the quorum
holds again, and that held window re-bases back.

Measured 2026-10-01 on the capture-clock bakeoff, one binary for every column (the
`issue-1691` tree, which carries both switches):

| | default | default, both switches | scoring pin | scoring pin + `OD_HELD_REBASE=on` |
|---|---|---|---|---|
| rig-20260918 (2 windows) | 38/40, 0 phantoms | 38/40, 0 phantoms | 38/40, 0 phantoms | 38/40, 0 phantoms |
| rig-20260922 (2 windows) | 44/46, 0 phantoms | 44/46, 0 phantoms | 44/46, 0 phantoms | 44/46, 0 phantoms |
| rig-20260929 dev / opening | 26..30 / 27..31 of 36 | 26..30 / 27..31 | 20..28 / 21..29 | 20..29 / 21..30 |
| pooled | 135..143/158 | 135..143/158 | 123..139/158 | 123..141/158 |
| held votes with a camera moving up, per r18 / r22 / r29 run | 0 / 0 / 0 | 0 / 0 / 0 | 1 / 0 / 2 | 1 / 0 / 2 |

- **On the default count it never fires.** No vote on any fixture holds an arrival, and the
  default with both switches publishes exactly what the default does, in all seven replays.
- **On the scoring pin it fires once per r18 run and once per r29 run.** r18's is v4.3's
  miss, held at DART_2; the next window is the takeout, so nothing publishes differently.
  r29's is v6.2's D5, held at DART_1 (camera 2 22,233 px, cameras 1 and 3 595 and 360). The
  next window then publishes S1 (geometric, SOLVED, 2 constraints) where the pin published
  MISS for D5 and S1 together, so v6.3 is exact in both windows. r29's other held vote is
  at CLEAN (#1691's case), which this switch does not touch.
- **Live on #1689.** Runs 1-3 of 2026-09-30 (the #1689 build, 48 called throws plus an
  unannotated run) hold one arrival, at CLEAN (run 2 visit 7's miss). None is this switch's
  case. On v0.1.13 the same day, five of 39 throws were held at DART_n, one of which (visit
  13) cost the next dart its score.

It stays opt-in: on the default count, which #1689 made, it has nothing to act on in the
fixtures or the live runs. Its case is an arrival the rim count still cannot carry (a miss
a second camera does not see even to the rim), and on the scoring pin, where that case
exists, it is strictly better by one dart.

**A held arrival and the clean reference (#1691), opt-in.** When the vote reconciles CLEAN,
every camera re-bases its clean reference to the window (#1518), including a camera that
voted a dart the quorum refused. Live on 2026-09-30 (v0.1.13) five arrivals were held at
CLEAN that way (visits 9-11's misses, camera 2 or 3 at 5,508-17,658 px, the others 0-11),
and each camera adopted the miss as clean. `OD_CLEAN_ADOPT=agreed` lets only a camera that
voted CLEAN adopt: a CLEAN candidate, a reversion (#1518) or #1552's memory. A voter that
voted a dart keeps its reference, its working background takes the window (so its next
fresh figure is only what arrives next), and it logs `I1691 CLEAN REFERENCE KEPT`. It adopts
at the next CLEAN it votes itself. The issue's wording, "above the CLEAN ceiling", is not
the test: at #1514's takeout every camera is above the ceiling on the old reference and
votes CLEAN by reversion, and a ceiling test would wedge the board at DART_3 again.

Measured 2026-10-01 on the same binary and bakeoff as #1690 above:

| | default | default, both switches | scoring pin | scoring pin + `OD_CLEAN_ADOPT=agreed` |
|---|---|---|---|---|
| rig-20260918 (2 windows) | 38/40, 0 phantoms | 38/40, 0 phantoms | 38/40, 0 phantoms | 38/40, 0 phantoms |
| rig-20260922 (2 windows) | 44/46, 0 phantoms | 44/46, 0 phantoms | 44/46, 0 phantoms | 44/46, 0 phantoms |
| rig-20260929 dev / opening | 26..30 / 27..31 of 36 | 26..30 / 27..31 | 20..28 / 21..29 | 20..28 / 21..29 |
| pooled | 135..143/158 | 135..143/158 | 123..139/158 | 123..139/158 |
| `I1691` kept, per r18 / r22 dev / r22 opening / r29 run | 0 | 0 / 0 / 0 / 0 | 0 | 0 / 0 / 1 / 1 |

- **On the default count it never fires**, and no replay publishes differently.
- **On the scoring pin it fires once per r29 run and once on r22's opening window, and no
  publication moves.** r29's is v7.1's miss, held at CLEAN (camera 2 12,569 px); v7 then
  publishes S20 S12 as without it, and the takeout adopts on all three cameras.
- **#1514 holds.** r22's firing is #1514's own takeout, visit 1's, where the parked dart's
  hole stays on the reference: cameras 1 and 2 vote CLEAN by reversion and adopt, camera 3
  (1,084 px, over its 182 px ceiling) votes DART_2 and keeps the calibration reference. The
  board reconciles CLEAN and publishes END, and at the next takeout camera 3 reverts
  (3,201 to 1,075 px) and adopts. Every r22 run publishes 7 (dev) and 8 (opening) ENDs, as
  without it. `testers/run_all.sh 1514-stall` passes under `OD_BOARD_COUNT=scoring
  OD_CLEAN_ADOPT=agreed` (28 windows, 9 with a CLEAN camera, 7 ENDs); it replays the dev
  window, where the switch does not fire.
- **Live on #1689.** Runs 1-3 hold one arrival at CLEAN (run 2 visit 7's miss, camera 2
  2,412 px, cameras 1 and 3 none). Every camera adopted, and the visit's T5 and 14 then
  published correctly and the next takeout reconciled normally. On v0.1.13 none of the five
  adoptions cost a later dart its score either: an adopted miss stays in "clean" only until
  the next reconciled CLEAN, which is the takeout that removes it, not for the evening.

It stays opt-in. It changes no publication on any fixture or on either count, and no live
run shows the adoption doing harm; it rests on reasoning, not a measured loss.

**The lone camera beside a rim-only camera (#1707), opt-in.** Live on 2026-09-30 with the
#1689 build (issue-1689-live, runs 2 and 3, 48 throws), the new publications brought a
new error. Every wrong published score was the DEGRADED single-camera fallback ("No
consensus, using single camera score") in a window where a camera was rim-only. Misses
read S5 (radius 0.47), S18 (0.658), S3 (0.461), D3 (0.994) and D14 (0.981), and an S2 read
D2 (0.954). In the same runs the fallback was right on S20 (0.871), S3 (0.84), S12, S4,
S18 and a real D11 (0.996), so refusing the fallback whenever a camera is rim-only would
lose real darts. `OD_RIM_FALLBACK=on` separates them with two facts the window already
has:

- **Rim-carried.** The board advanced only because rim-only cameras voted: fewer cameras
  than the quorum cleared the floor in the scoring area (`DartStateResult::rim_carried`,
  logged `I1707 RIM CARRIED`). Such a dart is at or beyond the double on the cameras that
  do not see it side-on.
- **No usable line.** The solver had no usable axis at all (its TOO-FEW story reads
  "0 usable constraint(s)").

When both hold and the lone reading lies inside the double (single, treble or either
bull), its tip is the dart's barrel or flight over the board, and MISS publishes. When the
lone reading is in the double and any camera was rim-only, the score publishes flagged,
with the candidate across the nearer wire: the single inside radius 0.977 (the band's
middle, 166/170), MISS outside. Both are logged `I1707 RIM FALLBACK`.

Against the live logs:

| live reading | truth | rim-carried, no usable line | `OD_RIM_FALLBACK=on` |
|---|---|---|---|
| S5 (0.47), run 2 | miss | yes | **MISS** |
| S18 (0.658), run 2 | miss | yes | **MISS** |
| S3 (0.461), run 3 | miss | yes | **MISS** |
| S20 (0.871), run 2 | S20 | no (1 usable line) | S20 |
| S3 (0.84), run 2 | S3 | no (2 cameras in the scoring area) | S3 |
| S18 (0.75), run 3 | S18 | no (2 cameras in the scoring area) | S18 |
| D3 (0.994), run 2 | miss | no (2 cameras in the scoring area) | D3, flagged, alternative MISS |
| D14 (0.981), run 3 | miss | yes, but in the double | D14, flagged, alternative MISS |
| D2 (0.954), run 2 | S2 | no (2 cameras in the scoring area) | D2, flagged, alternative S2 |
| D11 (0.996), run 3 | D11 | no (1 usable line) | D11, flagged, alternative MISS |

These are read from the logs' refusal stories, not replayed. A camera refused "not
straight" or "not a shaft" is counted as clearing the scoring-area floor, because its
figure is only fitted after it does.

On the capture-clock bakeoff, `OD_RIM_FALLBACK=on` publishes the same sequence as the
default in all seven runs: 135..143/158 pooled, 82/86 on r18+r22, 0 phantoms. Rim-carried
windows are rig-20260918 v4.3 (both windows) and rig-20260929 v6.2 and v7.1 (both
windows). No reading turns into MISS, because both fixture misses already publish MISS.
Two readings are flagged, in both windows: rig-20260922 v3.2's D20 (radius 0.979) and
rig-20260929 v6.2's D5 (0.994), each with MISS as the alternative and each still
publishing its correct score. The fixtures cannot measure the MISS rule, because they
hold no miss read deep in the board. It stays opt-in until a live run says it holds.

**The to-MISS half reads the radius (turnaus#1855), still opt-in.** Live on 2026-10-10
(build 2b56b48, 15:39) one visit put two rim-carried darts with no usable line through the
to-MISS branch with the identical story: a real S20 read at radius 0.926 and a miss read
S20 at 0.562. #1707's rule sent both to MISS, fixing one and losing the other. Under
`OD_RIM_FALLBACK=on` the lone reading now goes to MISS only when its own ruler puts it
inside **134.5 mm** (radius 0.791): the middle of the outer single band, halfway between
the treble's outer wire (107) and the double's inner wire (162). At or beyond it the
reading publishes as read, logged `I1707 RIM FALLBACK KEPT`, and #1773's RING-WIRE flags
it where it is near a wire. A reading with no radius goes to MISS as before. The double's
flag half is untouched.

Every rim-carried lone reading with no usable line that the records hold with a truth
(#1707's body and comments, and the table above; the session logs themselves were not
re-read for this):

| live reading | truth | radius, mm | #1707 | #1855 |
|---|---|---|---|---|
| 2026-10-10 15:39:19, S20 (0.926) | S20 | 157.4 | MISS (wrong) | **S20** |
| 2026-10-10 15:39:23, S20 (0.562) | miss | 95.5 | MISS | MISS |
| 2026-09-30 2.6.3, S5 (0.47) | miss | 79.9 | MISS | MISS |
| 2026-09-30 2.9.3, S18 (0.658) | miss | 111.9 | MISS | MISS |
| 2026-09-30 run 3, S3 (0.461) | miss | 78.4 | MISS | MISS |
| 2026-09-30 run 3, D14 (0.981) | miss | - | flagged, MISS offered | unchanged |

The line sits in the middle of the measured gap (111.9 to 157.4 mm), 22.6 mm from the
nearest miss and 22.9 mm from the real single. The risk is recorded: run 3's real S18 at
0.75 (127.5 mm) was lone beside a rim-only camera but not rim-carried; had it been, this
rule would have published it MISS. `testers/i1855_check.sh` holds the table with two
mutations (the radius keeps nothing: the 0.926 S20 turns MISS; the line moved in to the
25's wire: the 0.562 miss turns a score).

Bakeoff with `OD_RIM_FALLBACK=on` on the new binary (`OD_WINDOW_UNIT=cycles
testers/i1555_run.sh`, capture clock, 859 s, 2026-10-14): pooled **143..149/158**, r18+r22
**82/86**, every fixture row the documented baseline's. The fixtures hold no rim-carried
lone reading inside the double, so neither MISS nor KEPT fires on any of them; the flag
half fires on the same D20, D5 and D14 as before, publishing each one as read.

**The rim contradicts the lone reading, and MISS is offered (turnaus#1867), default.** Live
on board device/2 on 2026-10-15 (`OD_RIM_FALLBACK` unset; darts 2519-3004 thrown and checked
by the maintainer, 39 corrected), three misses published as scores through exactly #1855's
to-MISS window: rim-carried, 0 usable constraints, a lone reading inside 134.5 mm. In the same
checked span three darts with the identical story were left uncorrected, so their score stood.
The log does not separate them: the same camera in five of the six, the same `not straight`
refusal, the other two cameras rim only, and radii that interleave.

| dart | lone reading | radius, mm | truth | `OD_RIM_FALLBACK=on` | default now |
|---|---|---|---|---|---|
| 2787 | T6 (0.585) | 99.5 | miss | MISS | T6, flagged, MISS offered |
| 2788 | S18 (0.668) | 113.6 | miss | MISS | S18, flagged, MISS offered |
| 3002 | S6 (0.115) | 19.5 | miss | MISS | S6, flagged, MISS offered |
| 2707 | S19 (0.220) | 37.4 | stood | **MISS (lost)** | S19, flagged, MISS offered |
| 2881 | S3 (0.465) | 79.1 | stood | **MISS (lost)** | S3, flagged, MISS offered |
| 2946 | S2 (0.648) | 110.1 | stood | **MISS (lost)** | S2, flagged, MISS offered |

Turning #1855's to-MISS half on is therefore 3 fixed for 3 lost on the only checked day that
reaches it, and it stays opt-in. By default the reading now publishes as read, flagged with
MISS as #1556's alternative at 0.7, logged `I1867 RIM CONTRADICTS`; MISS replaces #1773's
RING-WIRE alternative on these windows. The score string does not move, so no count of correct
scores moves either way: the three misses become one tap instead of a typed correction, the
three hits are now flagged and stand. Outside the checked span the rule changes 14 darts of
the day, truth unknown: 7 unflagged readings become flagged, and 7 trebles near radius 0.60
(T20 twice, T2, T7, T5 twice, T6) offer MISS where RING-WIRE offered the single.

Of the six misses the issue names, three are not reached and are left as they publish: 2630
D19 was not rim-carried (two cameras cleared the scoring floor, both refused `not straight`)
and RING-WIRE already offered MISS; 2642 D11 had one usable constraint; 2728 D18 read in the
double, where the rim agrees with the reading and a real double stood on 18 rim-carried darts
of the checked span. `testers/i1867_check.sh` holds the rows from the log, with two predicted
mutations. It is not a replay: the kept frames are three stills per dart, not footage.

`OD_COOLDOWN_EXPIRY=spike` (#1650) and the mask, bull and axis switches
(`OD_MASK_UNSHIFT`, `OD_BULL_SUBPIXEL`, `OD_AXIS_UNSHIFT`) stay opt-in. One risk is
recorded, not measured on the capture clock. On the wall clock, when detector cycles
run at ~37 ms (a whole-clip replay at load 4-6), the hold moves rig-20260918 dev's
cooldown expiry onto v6.3's one-cycle splash, and the 2 is dropped (#1650,
`cooldownExpirySpikes`). At 33.3 ms a cycle, the rig's 30 fps, it is not.

**A doubles span the ring identity calls TREBLE (#1748), default.** Live on 2026-10-08
(68 visits, `opendartboard-main-0fb2ca3-windows-x64`, log `od-live-20261008`), thrown 19s
published as 3s: of the 262 `SCORE:` lines, eight S3/T3 publications sat at board angles
180.1-188.2° where the 19 is 189-207° (radii 0.47-0.74), the six flagged against a wedge
wire at claimed sigmas of 12.2-16.5 mm where the 20-wedge solves of the same session
claim 5-6 mm, and one unflagged at 0.9 ("S3 clears its nearest wedge wire -- 17.9 mm away
across a 16.5 mm one-sigma", radius 0.741, angle 180.8°). Every geometric score in the
session was "from 2 intersecting constraint(s) of 3 cameras, read through camera 1" --
and that `1` was a 0-based constraint index printed raw (rig-20260929's clean run says
`camera 0` on 23 of its 24 solves; every other sentence in a log numbers cameras from 1),
so it names camera 2. Camera 1 was not in any solve.

Camera 1's calibration block, read together, says why:

- `bull at (646,232) ... board radius 334.9 px`; `rings: every ring is where the board
  puts it -- the bullseye 0.0379 ... the 25 ring 0.0920 ... treble inner 0.5467 ... treble
  outer 0.6173 ... doubles inner 0.9311` (each against the traced ring at x1.0);
- `wire model: the fitted conic is 330 px where 532 px is this board's radius by its ring
  identity, so the ring that was traced is the TREBLE ring; the plane is built at
  1.588785 of it` (197 times, once per fit);
- `board model: scale through #1423's ring identity ... 2.46 px/mm at the bull ...
  residuals the bullseye [held-out] -2.4 mm, the 25 ring [held-out] -6.3 mm, the treble
  ring's inner edge [held-out] -41.6 mm, the treble ring's outer edge [held-out] -42.5 mm,
  the doubles ring's inner edge [fitted] -66.4 mm, the doubles ring [fitted] -65.3 mm`,
  and -- past the 700th character, where the issue stopped reading -- `REJECTED: the
  bullseye sits at 4.0 mm in model space where its band is 4.0..10.0 mm; the 25 ring sits
  at 9.6 mm where its band is 10.0..39.7 mm; the treble ring's outer edge sits at 64.5 mm
  where its band is 102.9..131.7 mm`;
- `SCORING: 3 of 3 cameras can be scored from` all the same, because that census read
  the ring and the wire count and not the fit; and in every TOO-FEW story camera 1's slot
  reads `cam 1: no accepted board fit, so nothing this camera saw can be placed on the
  board` (39 of them).

A bull at 0.0379 of the traced ring puts that ring at 6.35/0.0379 = 168 mm: the trace was
the doubles ring, and so was the span (335 vs 330 px). `ring_identity::identify` called
the span TREBLE because colour reached past 1.26 spans on a tenth of its rays -- the room
(#1731's red), which no fixture frame has -- and `conicOfDoublesFor` believed the identity
over the trace, so the plane's 170 mm sat at 524 px and every ring read at 1/1.589 of
itself: 170 x (1/1.589 - 1) = -63 mm on the fitted ring, which is the -65 the fit printed.
The fit REFUSED it, by #1485's held-out bands: the treble edges neighbour each other, so
their bands are narrow and the outer treble at 1/1.589 of itself (64.5 mm) is 38 mm
below its band; the bull and 25 ring were refused by a hair (4.0 vs 4.0, 9.6 vs 10.0),
their bands being 2.5x and 4x wide. So the issue's premise -- an accepted fit read
through on every dart -- is wrong, and so is the brief's "a uniform shrink stays in
band": it does for the bull and the 25 ring, and not for a treble pair. What the wrong
plane cost live was camera 1 as a constraint, on all 154 solves and the 39 TOO-FEW
windows: the 3/19 publications are two-camera solves of cameras 2 and 3, whose sigma on
that wedge's wire is 12-16 mm. The same wrong plane is what `ANCHOR: camera 1 is REFUSED
an anchor: two darts placed its wedge 20 at different wires` saw from the anchor's side
(the derived anchor reads the wire ring, which the vote path still scores from).

**Which camera it is.** The live log's camera 1 is `mocks/rig-20260929/cam_2.mp4`'s
camera, not cam_1's: on the 29th camera 2 read `bull at (646,232) ... board radius
332.4 px` and camera 1 `bull at (648,300) ... 199.7 px, 1.51 px/mm, wedge 16 at its image
south`, and on the 8th those are camera 1 and camera 2 respectively (bull (650,302),
199 px, 1.51 px/mm, wedge 16 south). The enumeration order swapped between the two days;
the physical camera did not move. On the 29th that camera calibrated with the doubles
identity, de-biased by 0.9825, residuals -3.5..+3.0 mm, numbers read. So the hypothesis
in the issue -- that the 335 px span IS the doubles ring -- is not an inference from the
residual arithmetic alone: the same camera at the same span is on a fixture, and it is
the doubles ring there. #1359's 0.59 is 1/1.589 on this camera; whether #1359's earlier
sightings were this mechanism the log cannot say, because they printed no identity line.

Two rules, both default, neither with a rig number in it:

1. **The fit refuses a scale its own fitted ring contradicts**
   (`board_model::fitBoardToCamera`, `fittedRingToleranceMm`). The fitted rings' residual
   was printed and never judged. It is 170 x (1/(conic x deBias) - 1) by construction --
   zero when the trace is the ring the plane says it is -- and is now held to the width of
   its own ring, 170 - 162 = 8 mm: a de-biased trace further than a ring-width from the
   wire is not on that ring. The refusal names the ring, where it sits, the wire, the
   width, the conic factor and the de-bias, and cites #1748. Cameras 2 and 3 of the same
   session read +3.0..+4.1 mm on the fitted outer ring and -1.5..-4.4 on the inner;
   rig-20260929's three cameras +2.9..+3.5 and -1.9..-3.3. What it adds to the held-out
   bands is the camera that has LOST its treble pair (rig-20260922 had them refused on
   every camera before #1499; live camera 2's first look traced no ring at all): with
   only the bull and the 25 ring held out, the same shrink is in band -- rig-20260929
   camera 3's rings read 0.0284 and 0.0736 of the board at x1.589, both inside -- and
   this rule is the one that refuses it. `SCORING:` now reads the fit and APPENDS to a
   scorable camera's clause, with the fit's own reason: "its board fit is REJECTED (...),
   so the solver places nothing it saw on the board and a dart is scored from it only by
   the vote". The count and the leading words are #1451's unchanged (live it would still
   say 3 of 3): the string vote, the DEGRADED fallback, does still score from such a
   camera; only the solver refuses it (`entry_intersection::constraintFrom`). And "read
   through camera N" prints N from 1 like every other sentence.
2. **The identity is cross-checked where it is spent** (`wire_processing::conicOfDoublesFor`,
   `ellipse_processing::trebleRingInsideTheTrace`). The reach is a reading about what lies
   OUTSIDE the span; the ellipse stage has one about what lies INSIDE the trace. A doubles
   ring has a treble ring at 0.58..0.63 of it; a treble ring has nothing coloured between
   its 25 ring (0.15) and itself, and what the tracer fills into the treble slots of a
   107 mm ring sits at 58..67 mm, outside the band either way (the treble mask is the
   colour inside the doubles area, `mask_processing`). So when the ratio puts the trace in
   the treble band AND both treble edges are observed in band at x1.0 of the trace, the
   trace is the doubles ring whatever lies outside it, the plane is built at x1.0, and the
   WARN names both readings and which won. Rule 1 stays underneath it.

**Measured (`testers/run_all.sh 1748`, 718 s on the 4-core box at load 6.8).** The frame
is rig-20260929 cam_2 at frame 90 (the live camera 1). Unpainted: identity DOUBLES at a
reach of 0.954 spans, span 332.4 px, trace 328.1 px, de-bias 0.9822, residuals +0.8 /
+0.4 / -3.5 / +1.2 / -2.6* / +3.1* mm (* fitted), accepted. With a 60° arc of board red
painted at 1.30..1.45 spans: identity TREBLE at a reach of 1.450, the span unchanged at
332.4 px, the plane built at x1.0 with the WARN naming both readings, and the same
residuals, accepted. With the cross-check planted out (mutation A) the same frame builds
at x1.5888, the fitted ring sits 65.6 mm from its wire, the held-out trebles 42.2, and the
fit is REJECTED naming the 25 ring (9.7 vs 10.0..39.7), the outer treble (64.8 vs
102.9..131.7) and the fitted ring. With both rules out (mutation B, which is 0fb2ca3) it
is the same refusal without the fitted-ring sentence -- so on 0fb2ca3 the tester is red
on section 2 (built at x1.589, refused) and on section 3 (the check does not compile
without `fittedRingToleranceMm`), not on an accepted fit. The pure check rebuilds the live
camera 1 at x1.589 as -2.5 / -6.4 / -42.3 / -43.0 / -65.3* / -63.7* mm (the log's -2.4 /
-6.3 / -41.6 / -42.5 / -66.4 / -65.3) and at x1.0 as +0.1 / -0.2 / -5.9 / -1.8 / -3.4* /
+4.3*, accepted; the six honest cameras' worst fitted residual is 4.9 mm (live camera 3).
rig-20260929 camera 3 with the treble pair zeroed, at x1.589: -1.8 / -4.0 on the bull and
25 ring, both in band, -66.8* / -65.7* on the fitted pair, refused by rule 1 alone.

Bakeoff before, on 0fb2ca3's binary (capture clock): rig-20260918 19/20 and 19/20,
rig-20260922 21/23 and 23/23, the vote pin 17/20, rig-20260929 26..30/36 and 27..31/36;
pooled 135..143/158 (85.4%), r18+r22 82/86 (95.3%), 0 phantoms -- the documented
baseline. No fixture camera has a fitted residual past 4.9 mm or a trace in the treble
band with trebles inside it, so no fixture publication can move; the after run was not
reached in this slice's budget and is for the merged-tree gate.

**Two-line solves across the 3/19 wire (#1766), measured; no default moves.** The same
live log: of its 154 geometric scores 152 were "from 2 intersecting constraint(s)"
(camera 1 refused, above), and eight thrown 19s published as 3s. `testers/i1766_census.py
--live` lists every two-line publication with its UNCERTAINTY, BOARD and LONE-WIRE
lines; the eight, by SCORE line (the LONE-WIRE line is the vote's lone reading of the
SAME event, and its `camera N` is a 0-based index: `camera 1` is the log's camera 2,
physically rig-20260929's cam_1; `camera 2` is the log's camera 3):

| line | score | angle | r mm | wedge wire | sigma across it | the vote's reading |
|------|-------|-------|------|-----------|-----------------|--------------------|
| 752  | T3 (flag T3/S3, ring 4.4/5.0) | 182.4 | 104 | 12.0 mm | <13.6 (ring won) | camera 2 S3 2.2 mm inside its wire, camera 3 T3 clear: S3 |
| 822  | S3 (flag S3/S19) | 186.8 | 95 | 3.7 mm | 12.2 | camera 2 T19, 7.8 mm clear: T19 |
| 947  | T3 (flag T3/T19) | 188.2 | 101 | 1.3 mm | 13.7 | camera 2 T19, 7.9 mm clear: T19 |
| 1667 | T3 (flag T3/T19) | 186.8 | 104 | 3.9 mm | 14.8 | no LONE-WIRE line: unknown |
| 1821 | S3 (flag S3/T3, ring 0.6/5.0) | 184.0 | 109 | 9.5 mm | unprinted | unknown |
| 2332 | S3 (flag S3/S19) | 180.1 | 79 | 12.3 mm | 12.9 | unknown |
| 2367 | S3 clears, 0.9 | 180.8 | 126 | 17.9 mm | 16.5 | unknown |
| 2444 | T3 (flag T3/T19) | 185.4 | 104 | 6.6 mm | 13.0 | unknown |

So "the cameras' own readings said 19" is shown for two of the eight (822, 947), refuted
on one (752: both cameras read 3) and unprinted on five -- a LONE-WIRE line prints only
when the vote had exactly one measured reading, and the live log prints nothing else about
the vote on a geometric publish. The sixteen 19s the same solves published sit at
194.7-206.2 deg; the eight 3s at 180.1-188.2; nothing in 189-194.

**What the sigma is.** A two-line solve is a 2x2 system: its covariance is
A^-1 diag(s1^2, s2^2) A^-T with A the two unit normals, and with equal line sigmas s the
major axis is s / (sqrt(2) sin(pair/2)). Nothing about the dart is in it beyond the two
lines' own sigmas (a floored 3 deg over the lever plus 4.5 px lateral: 4.0-7.5 mm on every
fixture row). `i1766_census.py` recomputes it from each solve's I1512CAM sigmaPerps and
I1512ENTRY pair angle, and on the bakeoff's 30 two-line solves at 8406446 (six logs, 17 darts) it
reproduces the claimed major axis to 0.2% on every row: pair angles 33.5-88.6 deg,
across-wire sigmas 5.0-9.3 mm. The widest is rig-20260929 window 11, cameras 1+3 at
33.5 deg on a dart at phi 150 (13.9 x 4.1 mm) -- the same physical pair as the live log's
2+3, and the live 12.2-16.5 mm is that pair crossing at 25-37 deg at the bottom of the
board, where the 3/19 wire is. The across-wire sigma of a two-line solve is the crossing
angle of the two cameras' lines on that wedge: the rig's figure for that place on the
board, and the hypothesis in the issue is confirmed. `i1766_twoline_check.cpp` holds it
on planted boards: the same dart from the same two cameras reads 2.46x the sigma at
27 deg that it reads at 70, each within 2% of the arithmetic.

**OD_SOLVE_CONTROL=on is not the mechanism and stays opt-in.** Its refusal is "uncontrolled
AND no placed tip within 15 mm", and every one of the 30 fixture two-line solves has one
(nearest tip 1.6-9.7 mm): `refused=0` on all 30, so the switch would publish exactly what
the default does on every fixture. The live eight print no tip distance, and the same
physical cameras with accepted fits placed tips on every fixture two-line solve, so the
switch cannot be shown to have moved any of them; hypothesis (a) in the issue is
unsupported. Measured on the bakeoff, switch-first on one binary (below): identical
figures with it off and on.

**No sigma figure sends a two-line solve to the vote.** The fixtures have no two-line
solve past 9.3 mm across its wire and the live eight sit at 12.2-16.5, so any figure
between would be fitted to those eight and nothing on disk could measure it -- #1322's
rule, and #1556's own refusal of k=0.5 one issue earlier. The measurable version, every
two-line solve to the vote, is refused by its numbers: the vote differs from the geometry
on 6 of the 30 (rig-20260922 v8.2 S4 the vote reads S18, v8.3 BULL it reads OUTER, both
windows; opening v1.2 S16 it reads S8; rig-20260929 dev v9.3 S19 it reads T19) and the
geometry is right on five of the six. r18+r22 would drop by three darts.

**The figure or the sigma (crossingSigmas 1.0 stays).** The sigma is honest -- it is its
two lines' crossing, to 0.2% -- and 17.9 mm across 16.5 mm is 1.08 sigma, past #1556's
one-sigma line by eight hundredths; the check rebuilds that dart on planted boards and it
reads SOLVED under 1.0 and WIRE-UNCERTAIN under 1.25. Moving the line to catch one live
dart is the fit #1556 refused. What was wrong with the sentence is that it said "clears"
across a 16.5 mm sigma without saying what a 16.5 mm sigma IS, so the reader could not
tell it from a dart's scatter. Now `decideBoundaryCall` appends the provenance
(`entry_intersection::sigmaProvenance`) to the UNCERTAINTY sentence, flagged or clear:
"(a two-line solve of cameras 2 and 3 crossing at 27.0 deg: the sigma is that crossing's,
and no third line checks it (#1766))". A controlled solve's sentence is byte-for-byte
#1556's and a vote publish stays silent. What takes the eight out of the two-line regime
is the third camera (#1748, landed) and the axis loss on stacked darts (#1684, parked);
a two-line solve on this wedge of this rig cannot resolve the 3/19 wire better than
+-12-16 mm, and now says so.

**Bakeoff, switch-first on one binary (2026-10-10, the dev build of 8406446 -- built
before the sentence above landed, which changes no score; the sentence is held by the
pure check and has not yet been seen in a replay -- capture clock,
`testers/i1555_run.sh`).** Before (the default): rig-20260918 19/20 and 19/20,
rig-20260922 21/23 and 23/23, the vote pin 17/20, rig-20260929 26..30/36 and 27..31/36;
pooled 135..143/158 (85.4%), r18+r22 82/86 (95.3%), 0 phantoms, rc 0. After
(`OD_SOLVE_CONTROL=on`): every figure the same, and `I1681CONTROL ... refused=1` on 0
solves of the six logs -- the one refusal #1681 measured on 2026-09-29 (rig-20260929
window 22, MISS -> D5) is gone, because after #1748 that window is a two-line solve of
cameras 1+3 with two placed tips within 15 mm. So on this tree the switch is a no-op on
every fixture, both ways, and the documented baseline holds with it off and on.
`i1766_census.py` over both runs reads the same 30 two-line rows: pair 33.5-88.6 deg,
across-wire sigma 5.0-9.3 mm, formula residual 0.2%, refused 0, vote differs on 6.

**A vote reading within its sigma of a ring wire (#1773), default.** Live on 2026-10-10
(build 2b56b48, 56 darts, `OD_SPIKE_THRESHOLD=0.006 OD_LONE_CAMERA=on`) three vote
publishes went out unflagged with a ring wire inside one sigma of the reading, and two of
them were the session's only unflagged wrong darts besides #1707's:

| time | thrown | published | the vote | BOARD line | ring wire | margin |
|---|---|---|---|---|---|---|
| 15:51:49 | S19 | T19 at 0.7 | lone, camera 1 | `ring=triple segment=19 radius=0.600382` | treble inner, 99 mm | 3.1 mm inside (102.1 mm from the bull) |
| 16:06:25 | S1 | OUTER at 0.9 | lone, camera 0 | `ring=outer radius=0.050671` | the bull's, 6.35 mm | 2.3 mm outside (8.6 mm) |
| 16:47:22 | BULL | OUTER at 0.9 | 2 cameras agreeing | `ring=outer radius=0.040479` | the bull's, 6.35 mm | 0.5 mm outside (6.9 mm) |

The first printed `LONE-WIRE: camera 1's T19 is 14.4 mm from a wedge wire, clear of the
5 mm sigma` -- true, and about the wrong wire: #1628's `wedgeWireMarginMm` measures the
wedge wires at 9 + 18k degrees and nothing else. The second printed no LONE-WIRE line
at all, because a ring-only reading has no wedge and the function returns -1 before the
check says anything. The third printed none because `agreeing == 2`, and nothing on the
vote path measured a ring wire for any reading: the only ring-wire awareness there was
#1707's rim fallback, the DOUBLE only and only under `OD_RIM_FALLBACK=on`.

Two rules, both default, both pure in `score_processing.hpp`:

1. **`ringWireMarginMm`** measures the reading's distance to the nearer of its own
   ring's two wires, by its own ruler: radius x 170 mm against the spec's 6.35 / 15.9 /
   99 / 107 / 162 / 170 (static_asserted against `DartboardSpec` beside
   `kScoringRadiusMm`), and names the ring across that wire. The wires are the published
   RING's edges, not the two nearest the radius: the ring is the ellipses' call and the
   radius the ruler's, and when they disagree (a treble by the ellipses at a ruler
   radius of 95 mm) the margin is to the edge the ruler has crossed and the alternative
   is the ring on its far side. The LONE-WIRE sentence now names both margins and the
   nearer: `camera 1's T19 is 14.4 mm from a wedge wire and 3.1 mm from the treble's
   inner wire (the ring wire is nearer), clear of the 5 mm sigma` -- its tail is still
   the wedge check's, and `I1628LONE` is byte-for-byte what it was.
2. **`checkVoteReadingAgainstRingWires`** applies #1628's 5 mm sigma (the floor on what
   one camera's ruler can say; reused, not fitted) to every vote reading that measured a
   radius, lone or consensus -- two cameras agreeing on the string "OUTER" is not a
   second measurement of the radius, the published radius is one camera's -- and not to
   a wedge-by-default reading, which already publishes at 0.5 as "nobody measured the
   wedge". Inside the sigma the ring across the wire is offered in #1556's shape
   (`alternative`, `boundary_kind` "ring", the confidence demoted to 0.7) and the score
   string does not move: `RING-WIRE: camera 1's T19 (alone) sits 3.1 mm from the
   treble's inner wire by its own ruler, 102.1 mm from the bull, inside the 5 mm sigma,
   so T19 publishes flagged with S19 across that wire at 0.7 (#1773)`. Clear, it says
   so (`clears ... 12.0 mm from the treble's inner wire ... clear of the 5 mm sigma`),
   on every vote publish (#1556 rule 3). `boundary` and `uncertainty` stay null on a
   vote publish, as docs/api.md says; the margin is in the log and in `I1773RING`.

Three decisions a reader may want to reverse:

- **A ring-only reading near the 25 ring's wire publishes unflagged, and says why.** An
  OUTER 0.9 mm inside the 25 ring's wire has a single across it whose segment nobody
  measured: `scorePoint` fills a bull's angle from slot 0 when the camera is not
  anchored -- an asserted 20 that `wedge_asserted` does not mark, because #1346 marks
  only asserted SCORES -- so naming "S20" from it would be naming the default. #1556
  rule 2: a flag that cannot name its second candidate is not a flag. Live case (2)
  flags because the bull's wire is the nearer (2.3 against 7.3 mm), not the 25's.
- **When both a wedge wire and a ring wire are inside the sigma, the ring across is
  offered and the sentence says the wedge wire is there, and nearer if it is.** A dart
  carries one `alternative`; this issue adds the ring one. The wedge neighbour is what
  #1628 measured acting on and refused, and the same question on the geometric path is
  #1782's. The pure check holds a T19 0.9 mm past the 3/19 wire and 3.1 mm inside the
  treble wire: S19 offered, `its nearest wedge wire is inside the sigma too, at 0.9 mm
  and nearer, said by LONE-WIRE and not offered (#1628)`.
- **The rim fallback's own flag stands where it is on and fired.** It is the same ring
  flag with its own sentence; by default it is off and this rule covers the double.

**Measured (`testers/run_all.sh 1773-ringwire`, 23 s).** The check rebuilds the three live
darts from their BOARD lines: 102.06 / 3.06 / 14.42 mm (the log's 14.4), 8.61 / 2.26 mm,
6.88 / 0.53 mm, flagged T19/S19 at 0.7, OUTER/BULL at 0.7, OUTER/BULL demoted 0.9 to
0.7. Mutation A (a scratch copy of the header reading every radius 50 mm further out)
fails exactly the 23 `ring:` and 2 `both:` assertions the check counts, the three live
shapes by name, and not one `pure:`; mutation B (the guard read as `agreeing != 1`)
fails exactly the 2 `both:` assertions, live case (3). The first tree run was red on
four assertions: a single at 95.2 mm was measured against the double's inner wire,
because the single's two bands were split at the 25-ring/treble midpoint; the split is
the treble's middle, 103 mm.

**The fixture count (`testers/i1773_census.py` over the bakeoff's seven logs, 2026-10-10).**
Of 154 matched darts the vote published 53; 48 of those measured a radius (the five
without one are the no-winner MISSes). **20 are inside the 5 mm sigma of a ring wire,
and the rule flags all 20** (none unnameable: no fixture OUTER sits near the 25 ring's
wire). 19 of the 20 are right today and keep their score with the ring across as the
alternative at 0.7; the one wrong is the vote pin's v1.1 (rig-20260918, `OD_SCORE_PATH=vote`),
S13 for a thrown T13 at 96.5 mm, 2.5 mm inside the treble's inner wire, whose alternative
T13 IS the throw. On the six default runs every near reading is right (15 of 30 checked,
half). `score_moved=0` on all seven runs: the published score equals the vote's string on
every vote dart. Five vote darts are wrong and clear of every ring wire -- all five are
wedge errors (the pin's v2.1 and v4.1, rig-20260922 dev v7.2 at 0.8 mm from the 3/19
wire, rig-20260929 v10.3 in both windows at 1.8 mm from a wedge wire), #1628's ground
and not this issue's. The twenty, with margins (per window; both windows read alike):
rig-20260918 v6.2 S7 at 4.6-4.8 mm inside the double's inner wire (alt D7);
rig-20260922 v3.2 D20 at 3.5 mm from the outer wire (alt MISS) and v4.1 S7 at 4.9 mm
from the double's inner wire (alt D7, its wedge wire 2.0-2.5 mm and nearer); rig-20260929
v2.2 T14 at 2.8 mm from the treble's inner wire (alt S14, wedge wire 1.1-1.3 mm and
nearer), v2.3 T11 at 3.9 mm from its outer wire (alt S11), v6.2 D5 at 1.1 mm from the
outer wire (alt MISS), v7.3 S12 from two cameras agreeing at 4.7 mm from the double's inner
wire (alt D12, 0.9 -> 0.7) and opening v9.3 T19 at 4.0 mm from the treble's outer wire
(alt S19); the pin adds v1.1 above, v2.2 T14 at 0.5 mm, v3.3 T20 from two cameras at
2.9 mm (wedge wire 0.9 mm and nearer) and v5.1 S15 at 1.0 mm. The two darts #1707's
opt-in flagged (rig-20260922 v3.2's D20, rig-20260929 v6.2's D5, each with MISS) are
now flagged by default by this rule, and the rest of #1707 is unchanged.

**Bakeoff on the new binary (capture clock, `testers/i1555_run.sh`, 2026-10-10).**
rig-20260918 19/20 and 19/20, rig-20260922 21/23 and 23/23, the vote pin 17/20,
rig-20260929 26..30/36 and 27..31/36; pooled 135..143/158 (85.4%), r18+r22 82/86
(95.3%), 0 phantoms -- every figure the documented baseline's. `testers/run_all.sh
1628-lonefix` passes in 400 s on the same binary (dev v7.2: near=5, reselected 0 by
default and 1 under the pin, as recorded), and its LONE-WIRE line for v7.2 now reads
`camera 0's S19 is 0.8 mm from a wedge wire and 5.7 mm from the 25 ring's wire (the
wedge wire is nearer), inside the sigma; ...the reselection is off..., so it stands`,
with `RING-WIRE: camera 0's S19 (alone) sits 5.7 mm from the 25 ring's wire by its own
ruler, 21.6 mm from the bull, clear of the 5 mm sigma` beside it.

## A corner offers the corner (turnaus#1782), default

**The live dart.** 2026-10-10 16:38:53, build 2b56b48 (`OD_SPIKE_THRESHOLD=0.006
OD_LONE_CAMERA=on`): a thrown **S19** published **T3**, flagged `T3 or S3`. A two-line
solve crossing at 48.3 deg, 5.3 mm sigma, at 188.03 deg and radius 0.6346: on the fitted
model 0.6 mm inside the treble's outer wire, and 0.6346 x 170 x sin(0.97 deg) = **1.8 mm**
on the 3 side of the 3/19 wire (189 deg). Both wires inside one sigma: the four cells are
T3, S3 (across the ring wire), T19 (across the wedge wire) and S19 (across both).
`decideBoundaryCall` measured the crossing to the NEAREST wire in sigmas and named the
one cell across it; Turnaus received `"alternative":"S3","candidates":["S3","S19","T19"]`,
the S19 there because a camera read it (#1721's runner-up), not because the flag offered it.

**The rule** (`score_processing::decideCornerCall`, pure, after `decideBoundaryCall`):
where the solve is within #1556's threshold (`Params::crossingSigmas`, 1.0) of a ring wire
AND a wedge wire and every cell can be named (the solver re-scores each side and the
diagonal through the same fit, `alternativeAcross` and `diagonalAcross`):

1. the three other cells are ranked by the solve's own covariance -- a bivariate normal
   over the offsets toward the two wires, with the floored across-wire sigmas
   (`sigmaRadialMm`, `sigmaTangentMm`) and the unfloored correlation between them; two
   cells naming one score (a single beside the 25 ring: the diagonal is OUTER again) are
   merged and their probabilities summed;
2. where a camera the solve did NOT use read one of those cells clear of every wire (its
   #1628 wedge margin and #1773 ring margin both at least 5 mm), that cell goes first.
   A reading inside its own sigma is another coin (#1782's 16:49 counter-case: 1 for 2);
3. the first is the flag's `alternative`; the rest are `BoundaryCall::others`, which
   `dart_candidates` ranks straight after it -- a corner cell some voting camera read
   first, then the rest in the flag's order, then the other readings and neighbours.

The published score never moves and the flagged set is #1556's (a corner is inside the
nearest wire's sigma by construction). The sentence keeps #1556's opening:
`UNCERTAINTY: T3 or S3, T19, S19 -- a corner, a ring wire 0.6 mm across a 5.3 mm one-sigma
and a wedge wire 1.8 mm across a 5.3 mm one-sigma, so T3 publishes now as the most
probable cell (34%) and is flagged; by the solve's covariance S3 29%, T19 20%, S19 17%; a
tap affirms it or appends another`. `OD_CORNER_FLAG=nearest` restores the one alternative
on the same binary and appends what the corner would have offered. Census line:
`I1782CORNER` (under `OD_GEO_SCORE=on`), counted by `testers/i1782_census.py`.

**What the live dart now offers depends on a camera number the issue text cannot settle.**
`LONE-WIRE: camera 1's S19 is 5.5 mm from a wedge wire` numbers cameras from 0 (it prints
`choice.camera`), while the solve's cameras "2 and 3" are 1-based since #1748. Read that way
the camera that read S19 is the solve's camera 2 -- USED -- and rule 2 does not fire: the
flag offers **S3, T19, S19** (alternative S3, as before; S19 now in the flag, and
candidates S3, S19, T19 as before because a camera read S19). If instead the S19 camera was
the one the solve left out, rule 2 fires and the flag offers **S19, S3, T19** with S19 as
Turnaus's `alternative`. The live log is on the maintainer's box; its `I1512ENTRY` story
(or, from #1787 on, `cameras_used`) says which.

**Measured (`testers/run_all.sh 1782-corner`, 50 s at load ~15).** The pure check holds the
live shape at every wedge sigma 5.0-9.3 mm (#1766's fixture two-line range) and rho
-0.6..0.6: S19 is offered in all 25; by covariance alone at rho 0 the order is S3, T19,
S19 (T3 34%, 29/20/17%); an unused camera's clear S19 goes first; a used camera's, one
2.9 mm from its wedge wire or 1.2 mm from its ring wire, does not; the same T3 8 mm from the
wedge wire is not a corner and its flag is #1556's byte for byte. Predictions stated first
and met exactly: doubling the wedge half of the threshold fails the 3 `reach:` assertions
only; disabling the promotion fails the 3 `clear:` only; dropping the diagonal fails the 6
`diag:` and the 3 `clear:` (the promoted S19 was the diagonal) and no `reach:` or `pure:`.

**The fixture count (`i1782_census.py` over the bakeoff, capture clock, `OD_WINDOW_UNIT=cycles`,
2026-10-11).** Every ACCURACY figure is the documented baseline's: rig-20260918 19/20 and
19/20, rig-20260922 21/23 and 23/23, the vote pin 17/20, rig-20260929 26..30/36 and
27..31/36; pooled 135..143/158, r18+r22 82/86; `score_moved=0` on all seven runs. Of 135
matched darts on the six default runs, **71 are flagged geometric publishes, 10 of them
corners** -- five darts, each a corner in both windows:

| dart | published | thrown | #1556 offered | the corner offers |
|---|---|---|---|---|
| r18 v1.1 | T13 | T13 | T6 | T6, S13, S6 |
| r22 v2.3 | T8 | T8 | S8 (dev) / T11 (opening) | S8, T11, S11 / T11, S8, S11 |
| r22 v5.1 | S4 | S4 | S13 | OUTER, S13 (OUTER is ring + diagonal merged) |
| r22 v8.1 | T1 | T1 | S1 | S1, T18, S18 |
| r29 v3.1 | S6 | S13 | S13 | S13, T6, T13 |

8 of the 10 publish right; the 2 wrong (r29 v3.1) have the truth across the wire #1556
named, and the corner keeps it first. **None has the truth across the wire the flag did
not name**, so on the fixtures the corner moves no right answer out of first place and
gains none; the first alternative changes on one dart (r22 v5.1, S13 -> OUTER, published
right). **A camera the solve did not use read nothing on any corner**: in all 10 every
voting camera's line was in the solve (r29 v3.1's two cameras both read S13 clear of every
wire, and were used). Over all 71 flagged darts the unused cameras read 8 times, 2 of them
clear (r18 v2.3's S5, the published score and the truth), so rule 2 is unexercised by the
fixtures and stands on the live argument alone. The live corner is the rig's 3/19 wire
under a two-line solve, which no fixture reproduces.
Run twice: on 78faa2f (the cells named only inside both sigmas) and on 7be8f4a (named
wherever both wires can flip the call, the threshold in the pure rule; 1238 s and 1665 s
wall at load 8-22). Every ACCURACY figure, every `I1721CANDIDATES` line and every
`I1782CORNER` decision field (flagged, corner, nearest, offered, cameras) is identical
between the two; only the measurement fields a non-corner now carries differ.

## The flag's threshold (turnaus#1815), opt-in

**What the sessions said.** The first two real sessions read back through turnaus#1786/#1789
-- casual board 17 on 2026-10-10 (526 darts) and board 20 on 2026-10-11 (294) -- flagged 237
and 159 darts, and 205 and 135 of those stood as published: a false-alarm rate of **0.865
and 0.849**. A flag that is usually wrong teaches the marker to ignore it. Both sessions ran
builds from before #1782, so their geometric flags are the single-alternative ones.

**Which rule raised each flag** (`testers/i1815_census.py --truth-line`). The decision is
recomputed from the truth line's own fields, never from the log: a geometric publish is
flagged where `margin_mm <= sigma_mm` (#1556's z <= `Params::crossingSigmas`, 1.0), a vote
publish where its ring-wire margin is under 5 mm (#1773; `ring_wire_mm` where the build
wrote it, otherwise recomputed from `radius` x 170 mm against the spec's wires as
`ringWireMarginMm` does). That reproduces the boards' own `flagged` on **819 of 820** darts;
the one is a 5.00 / 5.00 rounding tie. TRUE is `picked` alternative / candidate / typed (the
score was wrong); FALSE is `-` / `published`; `turn` (a Casual total naming no dart) and
`removed` are AMBIGUOUS and claimed by neither side.

| rule | board 17 false / true / ambiguous | board 20 | both |
|---|---|---|---|
| geometric, ring wire, two-line solve | 44 / 0 / 1 | 38 / 4 / 6 | 82 / 4 / 7 |
| geometric, ring wire, three-line | 24 / 1 / 6 | 17 / 0 / 0 | 41 / 1 / 6 |
| geometric, wedge wire, two-line | 49 / 6 / 5 | 28 / 2 / 2 | 77 / 8 / 7 |
| geometric, wedge wire, three-line | 55 / 0 / 3 | 33 / 1 / 4 | 88 / 1 / 7 |
| vote, ring wire (#1773), lone | 24 / 4 / 4 | 16 / 4 / 1 | 40 / 8 / 5 |
| vote, ring wire (#1773), consensus | 9 / 0 / 2 | 3 / 0 / 0 | 12 / 0 / 2 |

No #1707 rim flag fired (it is opt-in). Every flagged dart in both sessions is one of these
six. The vote rows are not a threshold question: their true flags sit at 1.3-4.8 mm from the
ring wire with false ones on both sides, and 22 of the 52 false ones are a double offered
`None` at the outer wire, of which one (board 20, D20 -> None at 1.6 mm) was true.

**The geometric flag is.** Every geometric flag a marker acted on -- 13 corrected through the
flag, one typed -- sat at **z <= 0.52**, z being the solve's margin in its own across-wire
sigmas; false flags are spread over the whole band (19 to 38 per tenth of a sigma, both
sessions pooled). The fixtures agree: of the bakeoff's 71 flagged geometric darts (six
default runs, #1782's binary) the five wrong ones sit at z 0.01-0.31 and **0.57**
(rig-20260929 dev v9.3, S19 published for a thrown T19, T19 offered). So the true flags
crowd the wire and the false ones do not, which is what an honest sigma predicts, and the
part of #1556's band beyond about 0.6 sigma has caught nothing anywhere.

**The rule** (`score_processing::tightenBoundaryCall`, pure, after `decideBoundaryCall` and
before #1782's corner): at **K = 0.7 by default** (since turnaus#1815's default, below;
`OD_FLAG_SIGMAS=<K>`, 0 < K < 1, moves it), a geometric flag whose
solve is further than K of its own sigmas from the wire publishes as a clear call: no
alternative, no corner cells, confidence 0.9, and the sentence
`UNCERTAINTY: S5 clears its nearest wedge wire -- 4.7 mm away across a 5.0 mm one-sigma
(0.94 sigma), outside the flag's 0.70 (OD_FLAG_SIGMAS, #1815); #1556's 1.0 would have
flagged it with S20`. **The published score never moves**; the vote path's flags are not
touched. Unset is the default 0.7; **`OD_FLAG_SIGMAS=off`** -- or any other set value: empty,
a word, 0, a negative, 1 or anything above -- is #1556's 1.0, byte for byte (a K above 1 would
loosen the flag and is refused). Census line `I1815FLAG window= z= k=
default= flagged= score= alt= kind=` under `OD_GEO_SCORE=on`; `testers/i1555_run.sh`
forwards the switch.

**The value was 0.7, the default from turnaus#1815's decision of 2026-10-13 until turnaus#1874
moved it to 0.6 (below).** 0.7
is the fixtures' 0.57 with 0.13 sigma to spare (0.6 would leave 0.03). It was proposed opt-in
because it is read off fourteen session darts and five fixture ones; the maintainer turned it
on after the third session (device/2, 2026-10-13, 1329 darts, below) cut 132 more false flags
and no true one. It makes the flag rarer, not right: the real fix is a different approach,
commissioned separately.

**It does not reach the vote path's ring-wire flag (#1773).** `checkVoteReadingAgainstRingWires`
is called with its default `sigmaMm = kLoneReadingSigmaMm` (5 mm) and its flag is spent straight
into the vote publish (`result.boundary_flagged = ring_wire.flagged`); `flagCrossingSigmas()` is
read in one place, `tightenBoundaryCall` on #1556's geometric call, which a vote publish never
flags (`decideBoundaryCall(geometryPublished = false, ...)`). So every lone double inside the
5 mm sigma is still flagged, and #1707's argument for closing on RING-WIRE stands.

`turn` darts (a Casual total corrected after the takeout, naming no dart; turnaus#1819) and
`removed` ones are set aside from both tallies: 19 + 2 of board 17's flags and 12 + 1 of
board 20's. The false-alarm rate below is false / (false + true) with them out; the issue's
own figure, which counts them as false, is beside it.

| | flags | false cut | true lost | set-aside cut | set aside, kept | false-alarm rate | issue's figure |
|---|---|---|---|---|---|---|---|
| board 17, K = 1.0 (today) | 237 | - | - | - | 21 | 0.949 | 0.865 |
| board 17, K = 0.7 | 177 | 58 | **0** | 2 | 19 | 0.930 | 0.831 |
| board 17, K = 0.6 | 162 | 72 | 0 | 3 | 18 | 0.924 | 0.821 |
| board 20, K = 1.0 (today) | 159 | - | - | - | 13 | 0.925 | 0.849 |
| board 20, K = 0.7 | 123 | 34 | **0** | 2 | 11 | 0.902 | 0.821 |
| board 20, K = 0.6 | 110 | 45 | 0 | 4 | 9 | 0.891 | 0.818 |
| board 20, K = 0.5 | 98 | 55 | **1** | 5 | 8 | 0.889 | 0.816 |
| device/2 2026-10-13, K = 1.0 | 722 | - | - | - | 29 | 0.991 | 0.952 |
| device/2 2026-10-13, K = 0.7 | 584 | 132 | **0** | 6 | 23 | 0.989 | 0.950 |

**The flagged share of all darts**, recounted for the default (`i1815_census.py --truth-line
<file> --k 0.7 --k 1.0`, 2026-10-14; every truth line's recomputed flag agrees with the
board's on all but one dart each on board 20 and device/2):

| session | darts | flagged at 1.0 (off) | flagged at 0.7 (default) |
|---|---|---|---|
| casual 17, 2026-10-10 | 526 | 237 (45.1%) | 177 (33.6%) |
| casual 20, 2026-10-11 | 294 | 159 (54.1%) | 123 (41.8%) |
| device/2, 2026-10-13 | 1329 | 722 (54.3%) | 584 (43.9%) |
| casual 19 and 21, 2026-10-11..13 (four short truth lines) | 16 | 3 | 2 |
| all | 2165 | 1121 (51.8%) | 886 (40.9%) |

**The bakeoff at the default** (`testers/i1555_run.sh`, capture clock, no pins, 887 s at load
~2, 2026-10-14) is #1682's parent figure on every row: rig-20260918 19/20 and 19/20,
rig-20260922 21/23 and 23/23, rig-20260929 30..33/36 and 31..34/36, POOLED 143..149/158,
POOLED-r18+r22 82/86. The six default runs print the `outside the flag's 0.70` sentence on
19 darts (r18 2 + 2, r22 2 + 2, r29 4 + 7), the 19 the opt-in run of 2026-10-11 cleared.

**What it does and does not buy.** A quarter of the prompts go (60 of 237, 36 of 159) and not
one corrected dart loses its flag. The false-alarm RATE barely moves, 0.949 -> 0.930 and
0.925 -> 0.902 with the `turn` darts set aside, because even at z < 0.1 the sessions' geometric flags are 27 false to 3
true: most darts that close to a wire were right as published. No threshold makes this flag
mostly right; it can only make it rarer. The four ambiguous darts it clears -- three `turn`
corrections (board 17 19:31:43Z S19/T19 at z 0.81 and 19:36:39Z S20/S1 at 0.73, board 20
21:43:47Z S20/S1 at 0.78) and one `removed` (board 20 21:57:25Z S13/S6 at 0.79), all
three-line solves -- cannot be called either way from the line.

**The fixtures, replayed with the switch** (`OD_FLAG_SIGMAS=0.7 OD_WINDOW_UNIT=cycles
testers/i1555_run.sh`, capture clock, 1894 s at load ~20, 2026-10-11; `i1815_census.py --log`
joined to #1782's run of the same windows). Every ACCURACY figure is the documented
baseline's -- rig-20260918 19/20 and 19/20, rig-20260922 21/23 and 23/23, the vote pin
17/20, rig-20260929 26..30/36 and 27..31/36, pooled 135..143/158, r18+r22 82/86 -- and the
published score of every window of all seven runs is byte-identical to #1782's run. Of the
**71** geometric darts #1556's 1.0 flags, **52 stay flagged and 19 publish clear at 0.90**,
exactly the 19 the recomputation from #1782's logs named: 16 right as published (r18 dev
v3.2 S7, v3.3 T20; r18 opening v2.3 S5, v3.3 T20; r22 dev v4.2 T15, v6.2 S18; r22 opening
v6.2 S18, v8.3 BULL; r29 dev v4.3 S2, v7.2 S20; r29 opening v1.1 S5, v2.1 T9, v3.3 S2, v4.3
S2, v7.2 S20, v8.1 T20) and three UNCLAIMED second detections of one throw (r29 dev window 18
S15 at z 0.71, window 41 S3 at 0.95 in both windows), which no alternative could have
helped. Every wrongly-scored flagged dart keeps its flag: r18 v5.1 T15 for S15 (0.30, 0.31),
r29 v3.1 S6 for S13 (0.06, 0.005), r29 dev v9.3 S19 for T19 (**0.569**, the nearest of all).

**The pure check** (`testers/i1815_check.sh`, registered as `1815-flagsigmas`, 59 s at load
~20). `i1815_flag_check.cpp` holds the rule on the real darts: the 14 session darts a marker
corrected through a geometric flag and the bakeoff's five wrong flagged ones, all still
flagged at K = 0.7; nine flags that stood (six session, three fixture), all cleared with
nothing offered; a corner beyond K offering neither its alternative nor its rest; the
sentence; the switch's parse; and, at every K and on every dart, the same published score,
with K = 1.0 returning #1556's call byte for byte. **Mutation proof, predictions printed
before each run and met exactly:** (A) the keep comparison read as `z <= k - 0.2` fails the
2 `edge:` assertions only -- board 20's S20/T20 at 0.524 and rig-20260929 dev v9.3 at 0.569,
the two real true flags between 0.5 and 0.7; (B) a flag beyond K left flagged fails the 11
`cut:` assertions only; (C) the parse's upper bound removed fails the one `parse:` assertion
that reads 1.5 and no other, since `tightenBoundaryCall` still leaves K >= 1 alone.

**Board 17's vote fields.** Board 17's build posted no `lone_wire_mm` or `ring_wire_mm`, so
its vote flags are recomputed from `radius` and the published ring on the 170 mm model; that
reproduces all 526 of its `flagged` fields. #1816 (the unflagged errors) is closed by
turnaus#1819's census: one real unflagged geometric error in both sessions.

**What only a live session can prove.** That a marker shown a quarter fewer prompts acts on
the ones left; that no dart between z 0.7 and 1.0 is wrong on another rig or another
thrower (both sessions are one rig, casual play, with 56 `turn` darts whose outcome is unknown);
and that the default can move. The corner (#1782) interaction is measured only on the
fixtures: both sessions predate it.

## The flag's width on device/2, 2026-10-13..16 (turnaus#1874)

**Why every geometric dart between 0.75 and 1.0 sigma was flagged: K = 0.7 was not running.**
The truth lines' `margin_mm / sigma_mm` *is* the quantity K is compared with: it is
`boundaryAcrossMm / sigmaAcrossMm` for the nearer wire in sigmas, which is `crossingSigmas`
(`entry_intersection.hpp`, the `z` the solve sets) and what `tightenBoundaryCall` reads. No
other rule flags those darts. The boards ran **v0.1.15**, and v0.1.15's `flagSigmasFrom`
returns #1556's 1.0 for an unset `OD_FLAG_SIGMAS` (`if (text == nullptr || *text == '\0')
return 1.0;`). The 0.7 default (d51d792) is in **v0.1.16**, tagged 2026-10-16 06:38 +0300,
after that morning's 06:00 restart, and a board takes a release at the next 06:00 restart.
Three measurements say the same:

* the `#1556` rule alone (`margin_mm <= sigma_mm`, `i1815_census.py --truth-line`) reproduces
  the boards' `flagged` on 1328 of 1329, 3085 of 3090 and 490 of 490 darts (the misses are
  vote rows and one 6.22/6.22 rounding tie);
* the sentence a K-cleared flag prints (`outside the flag's 0.70 (OD_FLAG_SIGMAS, #1815)`)
  occurs **0** times in the three days' logs, against 387, 856 and 169 ordinary `clears its
  nearest` lines;
* the darts in that band print #1556's flag, with no threshold named, including after
  2026-10-16's 14:04 restart:

```
[00:12:24.241] UNCERTAINTY: S5 or T5 -- the nearest ring wire is 5.0 mm across a 5.7 mm one-sigma, so S5 publishes now as the more probable candidate and is flagged; ...
[16:51:29.240] UNCERTAINTY: S20 or S1 -- the nearest wedge wire is 4.7 mm across a 5.0 mm one-sigma, so S20 publishes now as the more probable candidate and is flagged; ...
[16:56:07.258] UNCERTAINTY: S5 or T5 -- the nearest ring wire is 4.5 mm across a 5.0 mm one-sigma, so S5 publishes now as the more probable candidate and is flagged; ...
```

No geometric dart above 1.0 was flagged on any of the three days. The corner (#1782) does not
widen it: `decideCornerCall` returns its input unless that is already flagged.

So the issue's premise -- the flag runs to one sigma -- was true **of those boards on those
days** and is not true of fork main, where the default has been 0.7 since v0.1.16. What
remains is whether 0.7 is right.

**What 0.7 should be: 0.6 (the default since turnaus#1874).** Geometric darts inside each
day's corrected span (2026-10-13 darts 6-90, -15 2519-3004, -16 8-471), by the truth line's z;
"corrected" is `picked` alternative / candidate / typed, `turn` and `removed` are counted apart
(turnaus#1819). Every dart at z <= 1.0 was flagged and none above it:

| band (z) | 10-13 darts / corrected | 10-15 | 10-16 | all three | turn/removed |
|---|---|---|---|---|---|
| < 0.5 | 19 / 3 | 103 / 21 | 102 / 14 | **224 / 38** | 16 |
| 0.5 - 0.6 | 3 / 0 | 16 / 0 | 17 / 0 | **36 / 0** | 2 |
| 0.6 - 0.7 | 4 / **1** | 17 / 0 | 18 / 0 | **39 / 1** | 1 |
| 0.7 - 1.0 | 11 / 0 | 40 / 0 | 59 / 0 | **110 / 0** | 5 |
| >= 1.0 | 29 / 0 | 104 / 0 | 163 / 0 | 296 / 0 | 10 |

Flags in the spans, by threshold (`testers/i1874_check.sh`), and corrected darts losing their flag:

| K | 10-13 | 10-15 | 10-16 | all | corrected losing the flag |
|---|---|---|---|---|---|
| 1.0 (what the boards ran) | 37 | 176 | 196 | 409 | - |
| 0.7 (v0.1.16) | 26 | 136 | 137 | 299 | 0 |
| **0.6 (default)** | 22 | 119 | 119 | **260** | **1** |
| 0.5 (the issue's proposal) | 19 | 103 | 102 | 224 | 1 |

Over the three whole days (no span) the geometric flags are 1651 at 0.7, 1418 at 0.6 and 1215 at
0.5. The one correction between 0.5 and 1.0 is 2026-10-13 dart 43
(`01M4TRRGGTCXEHZG0C9HKDM52F`), S12 flagged with S5 at z 0.68 and typed `None`: the dart was
not a wire call at all, and the S5 the flag offered could not have fixed it. Every dart a
marker corrected *to a cell* in all seven truth lines (2026-10-10..16) sat at z <= 0.48.

**Why not 0.5.** It clears 36 more flags in these spans, every one of a dart that stood, but
it loses the two true flags #1815's tester holds between 0.5 and 0.6: board 20's S20 typed
`None` at 0.524 and rig-20260929 dev v9.3's S19 for a thrown T19 at 0.569, where the flag
offered exactly the thrown T19. That fixture dart is the only wire error above 0.5 anywhere in
the data, and 0.6 keeps it with 0.03 sigma to spare. So 0.6 takes about half of what 0.5
would (39 of 75 flags in the spans, 13% of 299) and loses no flag that offered the right cell.
What it costs is the typed-`None` dart's prompt.

**What it does not change.** No score moves, the vote path is untouched (#1773's RING-WIRE and
#1875's LONE-UNCHECKED do not read K), and the corner only refines a flag that survived.
`OD_FLAG_SIGMAS=0.7` restores v0.1.16; `OD_FLAG_SIGMAS=off` is #1556's 1.0. A cleared dart's
sentence names the threshold: `outside the flag's 0.60 (OD_FLAG_SIGMAS, #1815)`. The truth
line carries margin and sigma to two decimals, so a dart within 0.01 of 0.6 may sit on the
other side of it on the board; and the bakeoff was not re-run here (its ACCURACY cannot move,
and the count of `outside the flag's` sentences it prints will rise).

## Three-camera solves near a wire (turnaus#1844), measured, no change

**The question.** device/2 on 2026-10-13 had three corrected darts that were three-camera
geometric solves sitting on a wire (T16 -> S16, S6 -> S13, T1 -> S1, all z <= 0.17). Three
darts are not a rate: does a three-line solve near a wire publish the wrong side more often
than chance, or than a two-line one? `testers/i1844_wire_side.py <truth-line> ...` answers
from the truth lines alone (read through `i1815_census.read_truth_line`, by the columns
line), with #1815's verdict: CORRECTED is `picked` alternative / candidate / typed, STOOD is
`-` / `published` -- *nobody corrected it*, which is not proof it was right -- and `turn` /
`removed` are set aside. The camera class is the `cameras` count; one device/2 dart (S20,
stood) has three cameras and a `crossing_deg`, and is counted as three. `expected` is
sum Phi(-z) over a bucket's decided darts: the wrong-side publishes an honest Gaussian sigma
would predict, z being `margin_mm / sigma_mm`.

**Read:** casual/17 2026-10-10, casual/19 and casual/20 2026-10-11, casual/21 2026-10-11,
-12 and -13 (board 21's three lines hold 8 darts, 2 of them geometric, both stood) and
device/2 2026-10-13: 2,165 darts, 1,550 geometric.

| cameras | wire | z | posted | flagged | corrected (to) | stood | set aside | expected |
|---|---|---|---|---|---|---|---|---|
| 3 | ring | < 0.25 | 49 | 49 | 2 (alternative) | 39 | 8 turn | 18.5 |
| 3 | ring | 0.25-0.5 | 45 | 45 | 1 (alternative) | 41 | 3 turn | 15.0 |
| 3 | ring | 0.5-1 | 70 | 70 | 0 | 65 | 5 turn | 15.8 |
| 3 | ring | > 1 | 94 | 0 | 0 | 87 | 7 turn | 7.1 |
| 3 | wedge | < 0.25 | 41 | 41 | 2 (alternative) | 38 | 1 turn | 17.9 |
| 3 | wedge | 0.25-0.5 | 88 | 88 | 0 | 85 | 3 turn | 30.2 |
| 3 | wedge | 0.5-1 | 130 | 130 | 0 | 125 | 4 turn, 1 removed | 29.5 |
| 3 | wedge | > 1 | 175 | 0 | 0 | 170 | 4 turn, 1 removed | 10.3 |
| 2 | ring | < 0.25 | 82 | 82 | 2 (alternative) | 74 | 6 turn | 34.5 |
| 2 | ring | 0.25-0.5 | 78 | 78 | 1 (alternative) | 73 | 4 turn | 26.6 |
| 2 | ring | 0.5-1 | 105 | 105 | 1 (typed) | 100 | 4 turn | 23.6 |
| 2 | ring | > 1 | 137 | 0 | 0 | 133 | 3 turn, 1 removed | 9.8 |
| 2 | wedge | < 0.25 | 101 | 101 | 6 (alternative) | 88 | 7 turn | 42.5 |
| 2 | wedge | 0.25-0.5 | 50 | 50 | 2 (alternative) | 46 | 2 removed | 17.1 |
| 2 | wedge | 0.5-1 | 110 | 109 | 1 (typed) | 105 | 4 turn | 23.9 |
| 2 | wedge | > 1 | 195 | 0 | 1 (candidate) | 186 | 8 turn | 12.3 |

**Within a sigma of the wire, three-line solves were corrected 5 times in 398 decided darts
(1.3%) and two-line ones 13 in 499 (2.6%).** The sessions disagree with each other: on the
casual boards three-line is the *better* class, 2 / 132 against 12 / 173 (Fisher p 0.03);
on device/2 it is the worse, 3 / 266 against 1 / 326 (p 0.33), and 3 / 61 against 0 / 107
under 0.25 sigma (p 0.046 -- a bucket chosen after the three darts that raised the issue, so
it does not count as a finding). Both classes are corrected **far less often than their
sigma predicts**: 18 corrected where an honest sigma expects about 295 wrong sides inside
one sigma, and at z < 0.25, where chance is a coin, 4 of 81 three-line darts and 8 of 170
two-line ones were corrected (5% both). The sigma is pessimistic, not optimistic (three
fifths of the three-line solves sit on the 5.0 mm floor); "wrong side more often than
chance" does not happen in either class.

**The radial side** (`I1844 SIDE`). Corrected three-line ring darts: T12 -> S12 inward (casual
17), T16 -> S16 outward and T1 -> S1 inward (device/2). Two-line: T13 -> S13 and D20 -> S20
inward, S7 -> D7 outward, S20 -> None (typed, no side). Every corrected dart near a ring wire,
vote included: 5 outward, 11 inward -- the inward ones mostly a vote double that was the
single (D5, D19, D1 -> S, plus geometric D20), the outward two of them a vote D -> None at the
rim. Not one-sided for three-line solves (1 against 2); the pooled lean (sign test p ~0.2) is
the double's inner wire on the vote path, which is #1773's ground, not this issue's.

**The frames** (device/2's kept frames, three cameras each). T1 -> S1 (one dart on the board):
camera 3 shows the tip just inside the treble's inner wire, the corrected side; cameras 1 and 2
put it on the wire itself and cannot say. T16 -> S16 and S6 -> S13: the frames hold three and
two darts, and I cannot tell which one is the dart named, so I cannot say which side its tip
is on.

**Verdict: noise, as far as these sessions can say.** Three-line solves near a wire are not
corrected more often than two-line ones pooled, both are corrected far less often than their
own sigma predicts, and the three device/2 darts sit in a bucket that holds them because the
issue was filed on them. What these lines cannot say: whether stood darts were right (nobody
was asked), and the 35 three-line `turn` darts (16% of the three-line ring darts under 0.25
sigma) whose wrong dart, if any, is unnamed.

## Body-sized windows: the takeout's arm (turnaus#1781), opt-in

**Live on 2b56b48** (`OD_SPIKE_THRESHOLD=0.006 OD_LONE_CAMERA=on`, 2026-10-10 16:24) the
thrower walked up for a takeout and the board published two darts nobody threw: a D11 at
16:24:28.362 (cameras 2 and 3 `not straight`, camera 1's lone tip), the END at 16:24:29.105
(`CLEAN BY REVERSION` on all three, camera 2 falling **69,193** -> 36,506 px), and an S2 at
16:24:30.081 (cameras 1 and 3 `not straight`, camera 2's lone tip). What let each through:
the state vote counts any fresh figure over the 0.10% floor as an arrival and nothing bounds
it from above, so the side-on cameras' arm met the quorum; #1707's rim count passed it
because the arm is in the scoring area; #1518's reversion reads only a fall and the arm's
arrival is a rise; and the scorer, with both side-on axes refused, published the end-on
camera's lone tip (`No consensus, using single camera score`). The figure that says
"body" was in the D11 window (camera 2's cumulative 69,193 px), but INFO prints it only
one window later, as the END's "fell from". The S2 window opened against a clean
reference adopted while the arm was still in frame (#1691's shape: all three cameras voted
CLEAN, so `OD_CLEAN_ADOPT=agreed` would not have kept any reference), and its own figures
are not in the log.

`OD_BODY_WINDOW` holds such an advance (`dart_processing.cpp`; pure predicates in
`dart_processing.hpp`):
- `size`: a camera that voted the arrival brought a fresh figure of at least **15% of its
  board** (`bodySizedFreshSharePercent`);
- `after`: a first dart's vote comes within **1,500 ms** of a takeout END that had a
  reversion vote in it (`arrivalAfterTakeoutHorizonMs`);
- `on`: both; `off` (default): neither. `OD_BODY_CENSUS=1` prints an `I1781BODY` line
  for every window any camera voted up, with each up-voter's fresh share and the time
  since the last reversion END, whatever the switch.

**Where 15% comes from.** The census over the seven bakeoff replays (capture clock,
`OD_WINDOW_UNIT=cycles`, the live switches): the largest fresh figure any up-voter brought
to a called dart is 9.96% of a board (rig-20260922 opening, window 1, camera 1, 21,508 of
215,925 px: v1.2's S16 read against the calibration picture holding the parked dart); the
next is 7.67% (rig-20260922 dev, camera 2), and every rig-20260918 and rig-20260929 dart is
under 6.7%. The live arm was 69,193 px cumulative on camera 2, 32.0% of the same rig's
camera-2 board on rig-20260929 (215,989 px); less two of that camera's largest fixture
darts (12,692 px each) for the darts already on the board, its fresh figure was at least
20.3%. 15% is 1.5x the largest fixture dart. **Where 1,500 ms comes from.** The S2's vote
came ~976 ms after the END's; the soonest fixture first dart after a reversion END is
4,433 ms (rig-20260922 opening; no other fixture window reconciles a takeout by reversion).

**The S2 question: hold a first dart within a second of the END?** On the fixtures it costs
nothing (the clause never fires: 7 first darts follow a reversion END, 4.4..97.7 s after it, all on
rig-20260922 opening). It is a refusal, not a deferral: after a CLEAN every working
background is empty, so a real dart refused there is still in the next window's fresh
figure and publishes with the next motion -- but a lone real dart with no later motion
would wait for the next dart and be read in one figure with it. No fixture dart is that
quick, and a thrower who has just pulled three darts is not back at the line in 1.5 s.

**Bakeoff (capture clock, `OD_WINDOW_UNIT=cycles`, `OD_SPIKE_THRESHOLD=0.006
OD_LONE_CAMERA=on OD_BODY_CENSUS=1`, 2026-10-11).** Off is commit 6a2e35e's binary, on is
0970113's; they differ only in the body constant (10% -> 15%), which only the switch reads,
and no fixture window reaches 10% either.

| | `OD_BODY_WINDOW` off | `OD_BODY_WINDOW=on` |
|---|---|---|
| rig-20260918 (2 windows) | 38/40, phantoms 2 (MISS, 0 scoring) | 38/40, phantoms 2 (MISS, 0 scoring) |
| rig-20260922 (2 windows) | 44/46, 0 phantoms | 44/46, 0 phantoms |
| rig-20260929 (2 windows) | 61..67/72 | 61..67/72 |
| pooled | 143..149/158 | 143..149/158 |
| r18+r22 | 82/86 | 82/86 |

No window is held on any run (no `I1781 BODY WINDOW HELD` line; the switch's startup line is
in all seven), and every `I1555 PAIR` and phantom row of all seven censuses is identical:
**no changed row**. rig-20260918's two phantoms are its v6 MISS window, present with the
switch off; they are the live switches', not this rule's.

`testers/run_all.sh 1781-body` (33 s) holds both predicates at their boundaries, on the
live figures and on the fixtures' nearest darts, and mutates each constant both ways:
30% and 3%, 900 ms and 5,000 ms each turn exactly one named assertion red, as predicted.
It stays opt-in: it rests on one live takeout whose log is the only evidence, and no
fixture holds an arm-sized window.

## A dart past three (turnaus#1793), opt-in

**What the code did** (read, then confirmed on the replays). The board counts arrivals itself,
CLEAN -> DART_1 -> DART_2 -> DART_3. A camera at DART_3 whose fresh figure cleared the floor
gave the candidate DART_3 (`Stay in DART_3`, `dart_processing.cpp`), which equals the board's
state, so the vote counted it as a stay; and `score_processing` publishes only on a state
change. So a board that had counted a dart nobody threw had no state for the visit's real
third dart: when the player removed the phantom in Turnaus ("There was no dart there",
turnaus#1723), the round had room again and nothing was pushed for the dart that filled it.
The client already treated `DROPPED` as ordinary: a `202`, settled, not retried, counted as
delivered, and logged once per push.

`OD_PAST_THREE=on` (`dart_processing.cpp`; pure decisions in `dart_processing.hpp`):
- a camera at DART_3 whose fresh figure clears the floor, or the rim floor (#1689), votes an
  arrival past three (`votesArrivalPastThree`), and the vote counts it as an up vote
  (`votesUp`) under the same quorum, the lone-camera rule (#1678) and the body hold (#1781);
- a quorum calls a dart and the board stays DART_3 (`reconcileVote`); everything that
  follows a called dart reads `windowCalledADart` instead of `final > previous`: the working
  backgrounds move (#1495), the tips are recorded (#1535), the reversion memory is cleared
  (#1552), the frames are kept (#1787), and a held past-three vote re-bases under
  `OD_HELD_REBASE=on` (#1690) exactly as a held vote does at DART_1/2;
- `score_processing` publishes it (`windowPublishes`) through the DART_3 case, and the line
  `I1793 PAST THREE` says so;
- the client says a `DROPPED` answer once per round at INFO and the rest at DEBUG
  (`push_answer.hpp`); a delivered takeout ends the round. Off: every answer is said, as before.

Turnaus decides whether the round has room: it counts the dart when a withdrawal left room
and answers `DROPPED` to a fourth dart into a full round (turnaus#1281). The takeout is
unchanged: CLEAN wins at quorum before any up vote is counted, from DART_3 as before.

**Bakeoff (capture clock, `OD_WINDOW_UNIT=cycles`, `OD_SPIKE_THRESHOLD=0.006
OD_LONE_CAMERA=on`, 2026-10-11, one binary, switch off then on).**

| | off | `OD_PAST_THREE=on` |
|---|---|---|
| rig-20260918 (2 windows) | 38/40, phantoms 2 (MISS, 0 scoring) | 38/40, phantoms 2 (MISS, 0 scoring) |
| rig-20260922 (2 windows) | 44/46, 0 phantoms | 44/46, 0 phantoms |
| rig-20260929 (2 windows) | 61..67/72 | 61..67/72 |
| pooled | 143..149/158 | 143..149/158 |
| r18+r22 | 82/86 | 82/86 |

**No changed row** in any of the seven censuses, and **no arrival past three pushed** on any
fixture: no `I1793 PAST THREE` line in any run (the switch's startup line is in all seven).
The detector logs are identical line for line once the timings and the capture anchors are
taken out, so no window was even held on a past-three vote (a held one would print a
`STATE VOTE` line with its up count). No fixture holds a fourth arrival: every window opened
on a board at DART_3 is the takeout. **No written turn changes** on any fixture.
rig-20260918's v6 is the phantom's shape (a MISS window where v6.1's unseen miss was) but not
#1793's: the round holds three windows and nothing arrives after them.

What is not measured: a past-three vote cast by a camera in a window the vote reconciled
CLEAN prints nothing, so how often the takeout's own motion votes past three on one camera
before CLEAN wins is not counted. `testers/run_all.sh 1793-pastthree` holds the decisions on
a replayed round (a phantom the player removes, then three real darts: S1 pushed and written
with the switch on, not pushed with it off; a fourth arrival into a full round pushed and
DROPPED with the written turn unchanged; a lone camera held; the takeout after it an END)
and mutates each decision with its prediction stated first. It stays opt-in: the fixtures
cannot show the case it is for, and only a live session can.

## A takeout of surround darts (turnaus#1783), opt-in

**Live on 2b56b48** (`OD_SPIKE_THRESHOLD=0.006 OD_LONE_CAMERA=on`, 2026-10-10 16:51) a visit of
three misses on the surround published three MISSes (`I1707 RIM CARRIED`, cameras `rim only`),
and the takeout that pulled them opened nothing: the log is silent from the post-dart window at
16:51:56 (`stays DART_3`, 9,343 / 32,153 / 5,894 px) to a second takeout's `CLEAN BY REVERSION`
END at 16:52:12, two further off-board darts later. The live log is not on this machine, so what
follows is read from the code and the figures the issue records.

**What the code says.** An event opens on one camera's frame-to-frame motion figure crossing the
entry (`processMotion`, IDLE and the cooldown's arm), and that figure is counted inside the
double's outer ellipse (`BoardExtent::edge`), while since #1689 the dart counts reach the rim.
The board was not stuck in an event: an event in `SPIKE_DETECTED` past 10 s logs a warning, a
settle that cannot finish is broken only by a quiet cycle (and the default, `OD_MOTION_FIX`
unset, finishes on the first one), and the 16 s include two throws from the oche, when nothing
is between a camera and the board. So the board was IDLE and **no camera's figure inside the
double crossed 0.006 while the darts were pulled**: a hand gripping darts between the double and
the rim is outside every figure that opens an event. 32,153 px on camera 2 needs no thrower: it
is three side-on darts at the size of that camera's largest fixture darts (12,692 px, #1781).

**The fixtures show the same thing.** `OD_MOTION_REGION_CENSUS=1` prints `I1783REGION`, both
counts, on every IDLE or cooldown cycle where either crosses the entry. rig-20260929's visit 12
(`miss d14 miss`) has its two misses as figures counted to the rim and not to the double: cycle
5039 (camera 1 0.0111 to the rim, 0.0001 to the double) and 5154 (camera 1 0.0335 against
0.0001). Neither opened an event, so those misses never published (#1537's shape, and why that
visit is AMBIGUOUS in the census). That visit's takeout opened because the hand reached the D14
inside the double (cycle 5233, 0.0631), one cycle after the hand first crossed the entry in the
surround (5232: 0.0304 to the rim, 0.0000 to the double).

`OD_MOTION_REGION=rim` (`motion_processing.cpp`; the masks and the share are pure in
`motion_processing.hpp`, `motionMasks` and `boardShare`) counts the motion figure out to the
rim, the ellipse `Region::tip_mask` is (the double's x 225.5/170), and keeps it a share of the
**double's** area, so the entry, the settle and every other ratio keep their units (#1689's
choice for the dart counts). Unset or anything else: counted inside the double, as before. The
board level the exposure hold reads (#1646) stays on the double. `I1783 OD_MOTION_REGION=rim`
says the switch at start-up.

**Bakeoff (capture clock, `OD_WINDOW_UNIT=cycles`, `OD_SPIKE_THRESHOLD=0.006
OD_LONE_CAMERA=on OD_MOTION_REGION_CENSUS=1 OD_WINDOW_CENSUS=1`, 2026-10-11, one binary,
switch off then on).**

| | off | `OD_MOTION_REGION=rim` |
|---|---|---|
| rig-20260918 (2 windows) | 38/40, phantoms 2 (MISS, 0 scoring) | 38/40, phantoms 2 (MISS, 0 scoring) |
| rig-20260922 (2 windows) | 44/46, 0 phantoms | 44/46, 0 phantoms |
| rig-20260929 (2 windows) | 61..67/72 | **67/72** |
| pooled | 143..149/158 | **149/158** |
| r18+r22 | 82/86 | 82/86 |

- **Every END closes on the same cycle** in all seven replays (`WINDOW CENSUS` closed cycles,
  6 / 6 / 7 / 8 / 6 / 12 / 12 ENDs), and every rig-20260918 and rig-20260922 census row is
  identical. No window is added there.
- **rig-20260929 gains two windows per run**, visit 12's misses: `CLEAN -> DART_1` (camera 1
  1,961 px, 3 up) and `DART_2 -> DART_3` (3 up), both published MISS, and the visit reads
  `MISS D14 MISS` exactly in both windows where it published D14 alone. Its END now closes
  from DART_3, on the same cycle.
- **No new phantom**, and no visit publishes more than was thrown.
- Of the rim-only crossings the census prints with the switch off (7 / 7 / 8 / 9 / 7 / 30 / 31
  per run), all but one per rig-20260918 run and three per rig-20260929 run are the cycle
  before a crossing of the double: the same event, one cycle earlier.

**Beside the other takeout switches.** `OD_PAST_THREE` (#1793) acts on a window at DART_3 that
does not reconcile CLEAN; neither run has one (every `DART_3 ->` window is an END), so it has
nothing to act on here. Live, it is the switch to watch with this one: a takeout of surround
darts now opens windows, and one read while the hand is still in the surround, counted to the
rim, could vote an arrival past three; Turnaus answers `DROPPED` into a full round. `OD_BODY_WINDOW`
(#1781) does not contradict it: this switch opens windows and that one refuses arrivals in them,
and the END this one restores is what its `after` clause counts from. The two new windows bring
fresh figures under 1% of a board, 5 s after the END.

`testers/run_all.sh 1783-region` (45 s) holds the masks on rig-20260929's camera-2 ellipse with
a patch in the surround, one past the rim and one on the board, and mutates the rim scale both
ways, the default's mask and the denominator, each predicted to turn exactly one named
assertion red. It stays opt-in: the fixtures hold no takeout of surround darts only, and the
live visit's own motion figures are not in its log.

## A takeout that leaves darts in the board, re-read as they are pulled (turnaus#1820), opt-in

**Live on casual board 20** (2026-10-11, the session in `sessions/2026-10-10-11/`, kept off
GitHub) a visit S7 (568,266), T10 (744,396), S4 (750,299) was taken out, and the END at
00:57:20.921 reconciled `CLEAN BY REVERSION` on all three cameras with **10,468 / 9,461 /
11,124 px** still over the reference (ceilings 183 / 213 / 217). A reversion reads a *fall*
of at least a dart from the previous window, not a board under its ceiling: the T10 had been
pulled (a fall of 7,459 / 3,692 / 1,665 px), and the S7 and the S4 had not. #1518 then adopted
those frames as clean on every camera, so pulling the S7 and the S4 afterwards was a change
against the new reference *at their own pixels*, and the vote read each as an arrival there:
an **S7 0.0 px** from the S7 (+2.41 s) and an **S13 9.2 px** from the S4 (+4.49 s; the S4 was
first solved from two lines at 15.6 mm sigma, re-solved from three). Both removed by the
thrower. They took two of the next visit's three slots, so its later real darts met a board
at DART_3 (00:58:04 `stays DART_3`; that turn was corrected).

The proof that the adopted reference held both darts is the next END: 00:58:20 left
**10,461 / 9,464 / 11,126 px**, the 00:57:20 residue to within 10 px: the same two
silhouettes, once present against a clean reference and once absent against one holding them.
The same shape at 01:00:39 (9,551 / 13,600 / 9,237 px left) re-read an S16 and a T4 at
**0.0 px** (+2.17 s, +4.29 s), not corrected in the truth.

**Why not "an END that does not adopt"** (#1691's direction): refusing the adoption leaves a
partial takeout's reference at the scene before it, and an END that does not reconcile wedges
the board at DART_3, which #1518 exists to prevent. The darts' positions are on the record,
and only a reversion END can adopt a reference with darts in it, so the rule is on the
published position.

`OD_REREAD_HOLD=on` (`geometry_detector.cpp`; pure rule and memory in `dart_processing.hpp`):
a dart published from CLEAN, before anything else in the visit, within **6,000 ms** of an END
that reconciled with a reversion vote, and within **12 px** through the same camera of a dart
of the visit that END closed, is not published; the advance is withdrawn
(`withdrawCalledDart`: the state goes back to CLEAN and its #1535 tips come off the record),
and the working backgrounds stay on that window, as #1690's held re-base leaves them, so the
pull is not the next dart's fresh figure. A held dart leaves the hold armed for the next pull;
the first dart published disarms it. `I1820 REREAD HELD` says so at INFO. `OD_REREAD_CENSUS=1`
prints an `I1820REREAD` line for every dart published while the hold is armed.

**The figures, from board 20's whole log** (truth line beside each):

| repeat | after | distance | since END | truth | rule |
|---|---|---|---|---|---|
| 00:57:23 S7 | reversion END | 0.0 px | 2,410 ms | removed | held |
| 00:57:25 S13 | reversion END | 9.2 px | 4,494 ms | removed | held |
| 01:00:42 S16 | reversion END | 0.0 px | 2,174 ms | not corrected | held |
| 01:00:44 T4 | reversion END | 0.0 px | 4,292 ms | not corrected | held |
| 00:56:04 T13 | reversion END | 8.5 px | 7,276 ms | typed S7 | stands |
| 00:59:20 D20 | reversion END | 4.2 px | 7,840 ms | corrected to a miss | stands |
| ten darts, 1.4..11.7 px | ENDs under the ceiling | | | the thrower's grouping on 20/1 | stand (not armed) |

12 px is the census's `REREAD_PX` (#1819), so the census and the hold name the same darts; it
is not what separates a re-read from a grouped throw (ten of those are within it), the
reversion END is. The nearest real first dart inside the horizon of a reversion END is
01:23:06's S5 at 50.6 px. **6,000 ms** sits between the latest pure pull (4,494 ms) and the
earliest window where a late pull and the next throw were one window (7,276 ms): holding
those would lose the throw where publishing it costs a correction. Six points, one thrower.

**Bakeoff (capture clock, `OD_WINDOW_UNIT=cycles`, `OD_SPIKE_THRESHOLD=0.006
OD_LONE_CAMERA=on OD_REREAD_CENSUS=1`, 2026-10-11, one binary, switch off then on).**

| | off | `OD_REREAD_HOLD=on` |
|---|---|---|
| rig-20260918 (2 windows) | 38/40, phantoms 2 (MISS, 0 scoring) | 38/40, phantoms 2 (MISS, 0 scoring) |
| rig-20260922 (2 windows) | 44/46, 0 phantoms | 44/46, 0 phantoms |
| rig-20260929 (2 windows) | 61..67/72 | 61..67/72 |
| pooled | 143..149/158 | 143..149/158 |
| r18+r22 | 82/86 | 82/86 |

**No changed row**: every `I1555 PAIR`, phantom and accuracy row of all seven censuses is
identical, and every replay's `SCORE` lines (score, position, confidence, camera) are
identical in order with timestamps taken out: the same 6/6/6/7/8/12/12 ENDs and
20/20/20/21/22/34/34 darts (r18 dev, open, pin; r22 dev, open; r29 dev, open).
No dart is held (no `I1820 REREAD HELD`). The census armed once in seven replays: rig-20260922
opening, an S12 4,433 ms after a reversion END with no dart of the closed visit published
through its camera (`nearestPx=-1`, `reread=0`). The fixtures' takeouts pull every dart
before the END reconciles, so none holds this fault; the live log is the only evidence.
(The on run printed no startup line for the switch; it was forwarded (`I1555 FORWARD
OD_REREAD_HOLD=on`), and the line is now said at the first scored window.)

`testers/run_all.sh 1820-reread` (152 s at load ~16-22) replays board 20's visits through the
memory and mutates each figure and clause: radius 5 and 60 px, horizon 4,000 and 8,000 ms,
arming on any END, no disarming, comparing across cameras. All seven fail exactly the
assertions predicted beforehand.

## A dart in the board published as an unflagged MISS by the rim-only carry (turnaus#1821), opt-in

**Live on casual board 20** (2026-10-11 00:59:28, build 0.1.13-1798, `OD_LONE_CAMERA=on`; the
session in `sessions/2026-10-10-11/`, kept off GitHub) the third dart of a visit was thrown into
**single 13** and published `MISS` at 0.5, unflagged, `agreeing` 0; the thrower typed S13. The
window: `I1707 RIM CARRIED: 3 camera(s) moved up and 1 of them cleared the floor in the scoring
area`, then `TOO-FEW-CONSTRAINTS: 1 usable constraint(s) of 3 cameras` with cameras 1 and 2
`rim only`, then `SCORE: MISS | Camera: -1` with no `LONE-WIRE` and no `single camera score`
line.

**What it says, against the code that wrote it.** Camera 3 is the camera that cleared the
scoring floor and its line was the one usable constraint; one line cannot place an entry, so the
string vote published. The vote had **no reading at all**: the MISS is the no-winner MISS
(`State changed but no valid scores found`), so camera 3 either found no tip or found one that
read MISS (`aVoteIsCast` refuses a MISS a vote). #1707's carry decided only that the advance
stands; it did not decide MISS, but its sentence "at or beyond the double ring" is why the MISS
read as plausible. The log does not say whether camera 3 had a tip or where; the kept frames for
`01M4KX818T...` would.

**The one live figure that separates it from #1802's phantoms** is the usable line: 01:02:06 and
01:02:10 also had one camera clearing the floor, and that camera was `not straight` (3.90 and
10.06 px RMS against a 2.5 px gate), 0 usable; 01:02:08 had none clearing. On board 20 the
other rim-carried no-reading windows with one camera clearing on a usable line are 01:00:22,
01:13:01 and 01:15:22, all published None and not corrected (misses, or unconfirmed).

`OD_RIM_OFFER=on` (`score_processing.cpp`; the pure rule in `rim_offer.hpp`): on a rim-carried
dart the vote publishes as the no-reading MISS, where **exactly one** camera cleared the scoring
floor, that camera's constraint was **usable**, it found a **tip**, and its own angular ruler
**reads the wedge** at the tip (an unanchored camera's asserted 20 is refused), the MISS
publishes **flagged** with that wedge's single (`S<n>`) as the alternative. The score stays MISS
at 0.5, so no window it touches can publish a scoring dart. `I1821 RIM OFFER` says so at INFO.
`OD_RIM_OFFER_CENSUS=1` prints an `I1821RIM` line on every rim-carried dart, on and off alike,
with each camera's state, its tip's reading and radius, and the wedge at its tip.

**Bakeoff (capture clock, `OD_WINDOW_UNIT=cycles`, `OD_SPIKE_THRESHOLD=0.006 OD_LONE_CAMERA=on
OD_RIM_OFFER_CENSUS=1`, 2026-10-11, one binary, switch off then on).**

| | off | `OD_RIM_OFFER=on` |
|---|---|---|
| rig-20260918 (2 windows) | 38/40, phantoms 2 (MISS, 0 scoring) | 38/40, phantoms 2 (MISS, 0 scoring) |
| rig-20260922 (2 windows) | 44/46, 0 phantoms | 44/46, 0 phantoms |
| rig-20260929 (2 windows) | 61..67/72 | 61..67/72 |
| pooled | 143..149/158 | 143..149/158 |
| r18+r22 | 82/86 | 82/86 |

Every `I1555 ACCURACY`, `PAIR` and `POOLED` row is identical, and every replay's `SCORE` lines
(score, position, confidence, camera) are identical in order. What changes is the flag and the
#1721 candidates on five windows (the empty list becomes `S14` or `S1`), below. 1,315 s off,
1,093 s on, at load ~13. (`I1556PUBLISH` still says `flagged=0` on those windows: it reports
the solver's crossing, not the published flag.)

**Every row the switch touches is a real miss.** The census fires on two fixture darts, in five
of the seven replays:

| dart | thrown | window | scoring camera's tip | wedge | on |
|---|---|---|---|---|---|
| rig-20260918 v4.3 (dev, opening, pin) | MISS | 15 | camera 1, MISS on the surround, radius 1.112-1.116 | 14 | MISS flagged `S14` |
| rig-20260929 v7.1 (dev, opening) | MISS | 25 | camera 2, MISS on the surround, radius 1.030-1.032 | 1 | MISS flagged `S1` |

Both are #1707's own shape (one camera clearing the scoring floor on a usable line, the other two
`rim only`), and the fixtures hold no dart in the board that the carry published as MISS. So on
the fixtures the switch gains nothing and adds two false flags to real misses; on board 20 it
would flag the S13 (if camera 3's tip was in the 13) and up to three uncorrected Nones. The flag
moves no score, which is why it is behind a switch rather than refused, and the default stays
off. What would decide it: the kept frames of `01M4KX818T...` (did camera 3 find a tip, at what
radius: v4.3 and v7.1 read 1.03-1.12), and a live session with the switch on and a truth line.

`testers/run_all.sh 1821-rimoffer` (24 s at load ~10-13) holds `rim_offer::decide` on board
20's windows and mutates each clause: the usable line (both phantoms offered), the count (two
clearing cameras offered), the vote's reading, the carry, the ring (`D` for `S`), the switch,
the read wedge and the tip; all eight fail as predicted.

## A visit that closes short publishes its unseen darts as misses (turnaus#1537), opt-in

**Live on 2026-10-10** (build `2b56b48`, `OD_SPIKE_THRESHOLD=0.006 OD_LONE_CAMERA=on`) three
visits closed with two darts published for three thrown, each third dart a miss beyond the rim
that opened no event: 16:12 (miss, miss, miss: two `I1707 RIM CARRIED` MISSes, then nothing
until the takeout's spike), 16:21 (miss, miss, S3: D3 and S3 published) and 16:38 (S19, miss,
S19: S19 and T3 published). A Marker would have written three darts; Turnaus stored two. **The
maintainer's decision, the same day:** a visit that closes with fewer than three darts marks
the unseen ones as thrown misses.

`OD_VISIT_FILL=on` (`src/scorer/visit_fill.hpp`, applied in `Scorer::run`): at an END, a visit
that published **one or two** darts (a MISS is a dart) publishes `3 - n` MISSes first, then the
END. A visit that published nothing is not filled (an END with no dart has no round on the
server, and a spurious END would become three misses), nor is a visit of three or more. Each
inferred MISS is score `MISS`, confidence **0.5**, camera -1, no position, no board fields, no
candidates, the END's timestamp, and `path` **`inferred`**. `I1537 VISIT SHORT` is said at INFO
at every short END, on and off alike (so an off replay counts what the fill would add), and
`I1537 VISIT FILL` before each inferred MISS.

**What Turnaus receives.** The body of an inferred MISS is

    {"bounced_out":false,"confidence":0.5,"degraded":false,"flagged":false,
     "inferred":true,"path":"inferred","reference":"<ulid>","sector":"None"}

`sector` is `None`, so Turnaus scores it as the miss it is today. `inferred: true` (present
only on an inferred MISS; every measured dart's bytes are unchanged) and `path: "inferred"` are
how it can tell. Turnaus today (`AutoscorerDetectionController`, `CasualDetectionController`)
validates `reference`, `sector`, `bounced_out`, `suggestions` and the position and drops every
other key, so it **accepts the dart and ignores the mark**; showing an inferred miss as one, or
offering it for correction first, is a Turnaus follow-up. The score socket publishes it as a
plain MISS.

**Bakeoff (capture clock, `OD_WINDOW_UNIT=cycles`, `OD_SPIKE_THRESHOLD=0.006
OD_LONE_CAMERA=on`, 2026-10-13, one binary, switch off then on).** The accuracy censuses read
what the detector saw: under the switch `i1555_inside.sh` takes the inferred SCORE lines out of
the log it censuses and keeps the whole one as `<run>.filled.txt` (the first on run, without
that, refused rig-20260929 dev: `detected visit 12 holds a dart with no I1555PUBLISH line`).
Every replay's measured SCORE lines are identical off and on, and every `I1555 ACCURACY` row
is the baseline's: 38/40, 44/46, 61..67/72, pooled 143..149/158, r18+r22 82/86. 1,004 s off,
1,007 s on, at load ~6-7 with another checkout's gate alongside. Re-measured 2026-10-14 after
merging fork main (9e8b53a, #1682's defaults, #1838, #1855): every figure above and every row
of the table below the same, the measured SCORE lines identical off and on; 837 s off, 891 s
on, at load ~5-12 with a Turnaus gate alongside.

`testers/i1537_census.py` over each replay, joined to the truth line by visit order:

| replay | closed visits | short | inferred (on) | real miss | board dart | phantom |
|---|---|---|---|---|---|---|
| rig-20260918 dev | 6 | 0 | 0 | 0 | 0 | 0 |
| rig-20260918 opening | 6 | 0 | 0 | 0 | 0 | 0 |
| rig-20260918 pin | 6 | 0 | 0 | 0 | 0 | 0 |
| rig-20260922 dev | 7 | 0 | 0 | 0 | 0 | 0 |
| rig-20260922 opening | 8 | 1 | 2 | 1 | 1 | 0 |
| rig-20260929 dev | 12 | 1 | 2 | 2 | 0 | 0 |
| rig-20260929 opening | 12 | 1 | 2 | 2 | 0 | 0 |

- **rig-20260918:** nothing to fill. Every closed visit published three, visit 6's miss in the
  number ring included (published `MISS`, seen by all three cameras, #1587). Visit 7 is open at
  the end of the clip and has no END.
- **rig-20260922 opening, visit 1** (`8 16 miss`): published `S16` alone, filled with two
  MISSes. One is the real miss. The other is the **S8**, which is in the calibration picture
  (#1648, the opening window), so no window can see it arrive: it becomes a MISS where it was
  nothing. No score is replaced (the fill only adds), so the 8 was already lost; with the fill
  a correction changes a MISS instead of adding a dart. This is a fixture artefact of the
  opening window, not a dart the detector failed on the board. The dev window does not detect
  visit 1 at all (no END closes it), so its seven ENDs close truth visits 2-8 and nothing is
  filled; the ordinal join's truth column is shifted by one there, and every one of the seven
  is a whole visit either way.
- **rig-20260929, visit 12** (`miss d14 miss`): published `D14` alone in both windows, filled
  with the two misses exactly. (The fixture's truth note says this build's predecessor published
  nothing for visit 12 and two darts for visits 5, 6 and 11; on this build 5, 6 and 11 publish
  three and visit 12 publishes one.)
- **Phantoms: 0 on rig-20260918 and rig-20260922** (no inferred MISS in a visit the truth shows
  as three darts on the board), and 0 on rig-20260929.
- **The visit the thrower genuinely cut short** (two darts, then a takeout) is the case this
  gets wrong, and none of the three fixtures holds one: every truth visit is three throws. The
  Pi board's 2026-10-11 run had three two-dart visits whose third dart the thrower has not
  confirmed (#1537's last comment); under the switch each would gain a MISS.

`testers/run_all.sh 1537-visitfill` (249 s at load ~3; 187 s at load ~6 on fork main 9e8b53a, most of it the two compiles of
`turnaus_client.cpp`) replays the live session's three short visits through the ledger, the
shapes it must leave alone, and the body; eight mutations of a scratch copy (an empty END
filled, a visit of four, no reset, the END before its misses, the switch ignored, confidence
1.0, no path, the body's `inferred` struck) each fail exactly the assertions predicted
beforehand.

## A body at the board carried as darts by the rim-only votes (turnaus#1802), opt-in

**Live on casual board 20** (2026-10-11, build 0.1.13-1798, `OD_SPIKE_THRESHOLD=0.006
OD_LONE_CAMERA=on OD_KEEP_FRAMES=on`; the session in `sessions/2026-10-10-11/`, kept off GitHub)
the board published three MISSes between the takeout END at 01:01:58.525 and the next at
01:02:14.754, sixteen seconds in which nobody threw:

| window | `I1707 RIM CARRIED` | the cameras (the DEGRADED story) | published |
|---|---|---|---|
| 01:02:06.363 | 3 up, 1 clearing the scoring floor | 1, 3 `rim only`; 2 `not straight`, 3.90 px RMS | MISS 0.5 |
| 01:02:08.241 | 3 up, 0 clearing | 1, 2, 3 `rim only` | MISS 0.5 |
| 01:02:10.312 | 3 up, 1 clearing | 1, 3 `rim only`; 2 `not straight`, 10.06 px RMS | MISS 0.5 |
| 01:02:14.738 | END | `CLEAN BY REVERSION`: camera 2 from 25,835 to 270 px, 1 from 2,833, 3 from 3,063 | |

None of the three had a reading in the vote (no `LONE-WIRE`, no `single camera score`): each is
the no-winner MISS.

**What the frames would say is unmeasured.** The board was offline when this was written, so the
kept frames of the three references were not read, and what camera 2 was looking at (a thrower, a
hand, the floor) is argued from the figures, not seen. What the figures say: something stayed in
camera 2's view for at least three windows and left in one, back to 270 px off the scene the first
END adopted (its CLEAN ceiling is 213); cameras 1 and 3 saw only a dart's worth of it (2,833 and
3,063 px), at the rim.

**Two premises of the issue, measured.**
- *"no camera clearing the scoring floor"* holds for one window of three. In the other two camera
  2 cleared it, with a figure refused `not straight`. What none of the three had is a camera on a
  **usable line** in the scoring area -- the separator #1821 already named, and the one this rule
  uses.
- *"25,835 px, a hundred times its CLEAN ceiling and far beyond any dart window"*: the first half
  is arithmetic (121x 213 px), but the CLEAN ceiling is a noise floor, not a dart. Against darts
  it is not body-sized: 11.96% of camera 2's board (215,989 px, rig-20260929's, #1781's stand-in;
  the live log prints no board size), under #1781's 15%. In the same log a real three-dart visit
  (S20 S1 S20, the END at 01:23:02) reached 23,009 px on camera 2 and fell to 290, and on 2b56b48
  at 16:51 three real surround misses reached 32,153 px. A cumulative figure does not separate
  them.

**The rule.** `OD_RIM_BODY=on` (`dart_processing.cpp`; the pure predicate `rimCarryIsABody` in
`dart_processing.hpp`) holds an advance when all three hold:
- the rim-only votes carried it (#1707's `rim_carried`: fewer cameras than the quorum cleared the
  scoring floor);
- no voting camera cleared the scoring floor **on a usable line** (`cleared_scoring_floor` with a
  valid shaft axis), so #1821's S13 and the fixtures' surround misses, which each had one, stand;
- a voting camera's fresh figure is **11% of its board** or more (`rimBodySharePercent`), by
  #1781's measure, `freshFigureIsBodySized`: the fresh change counted to the rim as a share of the
  scoring-area board. The two issues share the measure, and the figure differs because the window
  does: at #1781's 15% this rule would be a subset of `OD_BODY_WINDOW=size` and could hold nothing
  that switch does not.

It logs `I1802 RIM BODY HELD`. `OD_BODY_CENSUS=1` prints an `I1802RIM` line on every rim-carried
window, on and off alike, with each up-voter's fresh figure and share and whether it was `rim`,
cleared on a `line`, or cleared on `noline`.

**Where 11% comes from.** From a CLEAN board, and on every window a hold keeps at CLEAN, the
working background is empty and the fresh figure is the cumulative one, so camera 2's 25,835 px
(11.96%) is what the rule reads in the third window. Below it: the largest fresh figure any
camera brought to any called dart on the seven bakeoff replays, 9.96% (#1781's census), and a
surround dart at about 5% (32,153 / 3). 11% is above every dart on record and under the one
phantom whose figure was printed. Both margins are thin, and the first two windows' figures were
never printed (`OD_BODY_CENSUS` was off): whether the rule would have held all three is not
known, which is why it is opt-in and why a live session should run it with `OD_BODY_CENSUS=1`.

**Hold until the next window confirms? Measured against, not built.** A dart stays and a body
leaves, but on board 20 the window after a rim-carried dart is the takeout in 12 of 29 (the third
dart of a visit), which is a reversion: confirmation would refuse every rim-carried third dart,
among them the thrown S13 (#1821) and accepted doubles (00:59:03 D20, 01:12:31 D10), or hold it
until the takeout, 2.7 to 41.7 s. For the other 17 the cost is the next window, a median 2.8 s
after (latency measured publication to publication). And it would have caught one phantom of
three: the window after the first and second was another arrival 1.9 and 2.1 s later, with the
body still in view, so each would have confirmed the one before.

**The census for the run.** The longer of the session's two log copies holds 29 rim-carried
windows. In 21 the DEGRADED story reads 0 usable constraints, the proxy here for the rule's
second clause: the three phantoms; uncorrected Nones at 01:02:59, 01:12:01, 01:13:04, 01:15:11,
01:24:47, 01:27:44, 01:33:58, 01:35:32 and 02:11:58; doubles the thrower kept (00:59:01 D1,
01:05:22 D12, 01:07:04 D5, 01:11:41 D11, 01:12:29 D13, 01:12:31 D10); a D20 corrected to its
alternative None (00:59:20); an S9 and one more window whose truth rows were not paired with
confidence. So the first two clauses alone would refuse kept doubles, and the third is what
keeps them: a single dart on camera 2 is under 6% (12,692 px, #1781's largest camera-2 fixture
dart). Their own fresh figures were not printed either. The 8 with a usable constraint (the S13
among them) stand whatever their size.

`testers/run_all.sh 1802-rimbody` (45 s at load ~12-14) holds `rimCarryIsABody` on the live
windows (the 01:02:08 window carrying the third window's figure as a stand-in, said in the
assertion), the largest fixture dart, a surround dart, #1821's S13 and a window the scoring area
carried, and mutates each clause with the prediction stated first: the figure at 15% (both
phantoms stand), at 9% (the fixture dart is held), any clearing camera keeping the dart (the
`not straight` phantom stands), no line keeping it (the S13 is held), and the carry dropped (a
scoring-area window is held). All five fail as predicted.

## Kept frames, the account per dart and the log upload (turnaus#1787)

**What a kept dart is.** The window that calls a dart averages each camera's frames while
the board settles (`dart_processing.cpp`, `window_frames`): one grey 8-bit picture per
camera at the camera's own size, the pictures the vote and the entry solve were read from.
Under `OD_KEEP_FRAMES=on` the vote that advances the board deposits them
(`src/detector/geometry/detection/frame_keep.hpp`), and the Turnaus client commits the
deposit under the dart's `reference` when it mints one -- only if the window ordinal the
published result names is the deposit's, so a window whose dart never published is never
served under the next dart's name. The `I1512`/`I1681`/`I1773` census lines printed about
that window ride beside the pictures, taken off the logger as they are written
(`logging::lineTap`, one pointer read per log line on every board that keeps no frames).

**What it costs, measured.** A kept dart is held RAW; it is PNG-encoded only when Turnaus
asks for it, on the client's push thread. At the rig's 1280x720 and three cameras:

| figure | bytes | how |
|---|---|---|
| one camera's settled frame, grey | 921,600 | 1280 x 720 x 1 |
| one kept dart, raw (what the buffer holds) | 2,764,800 | 3 x 921,600; `i1787_frames_check.cpp` reads it off the buffer |
| one kept dart as three PNGs (what leaves) | 1,158,466 (42% of raw) | MEASURED 2026-10-10: first frame of `mocks/rig-20260918/cam_1.mp4`, grey, and two transforms of it, 385,984 + 386,256 + 386,226; the check prints `MEASURED png_bytes_per_dart` on every run |
| the ring of ten (the default N) | 27,648,000 (26.4 MB) | ten darts; the eleventh pushes the first out |

So the default buffer is 26.4 MB on a Pi 4 with 4 GB and the same on the maintainer's
Windows box; `OD_KEEP_FRAMES=25` would be 66 MB, still under the 100 MB the issue asked
the buffer to stay under, and the pin is off unless set, at which point `deposit()` reads
one static bool and returns. The scoring thread pays one `clone()` per camera per published
dart and never an encode. The hypothesis in the brief -- about 8 MB raw per dart -- assumed
colour frames; the settled frames are grey, so it is a third of that. **Not yet measured on
the Pi itself**: the figures above are the buffer's own arithmetic, read off it in the
check on the x86 container; the Pi holds the same pictures at the same size.

**The account per dart.** `TurnausClient::detectionBody` now posts, beside #1366's bytes,
the numbers the log already prints about the dart (docs/api.md, "The rest of the board's
account"): `path`, `flagged`, `confidence`, `degraded`, `cameras_used` (numbered from 1 as
the log numbers cameras), a two-line solve's `crossing_deg` (#1766), `sigma_mm`,
`margin_mm` and `wire_kind` on a geometric dart, `agreeing` and `lone_wire_mm` on a vote
dart. They are filled in `score_processing.cpp` beside the sentences that print them and
carried on `ScoreResult` and `DetectorResult`; `ring_wire_mm` is filled beside #1773's
RING-WIRE sentence (`ring_wire.ring.marginMm`) on every vote publish that measured a
radius, -1 (absent from the body) where that sentence did not print. A result whose `path`
is empty (every hand-built dart in every tester) posts exactly #1366's bytes, which is how
`i1366_position_check.cpp`'s literal comparison still holds.

**The log upload** reads the file `--log-file` appends to, posts the lines since its last
acknowledged offset at every END on the push thread once the takeout is delivered, and the
rest at shutdown; the server (turnaus#1786) is the judge of the offset (a `409` names the
length it holds and the board moves there), so a lost answer or a restart never stores the
same bytes twice. `LogUploadLedger` in `turnaus_client.hpp` is the arithmetic;
`i1787_upload_check.cpp` walks a model of the route through a lost answer, a restart and a
server that lost its copy, and shows the count model it replaces losing the log on the
last of those.

## The scheduled restart at 06:00 (turnaus#1797)

**Why a working board stops.** ADR-0077 §7 lets the launcher look for an update only
before a start that follows a clean stop at least fifteen minutes old
(`src/launcher/update_moment.hpp`, `kQuietSeconds`). A board that is online around the
clock never starts, so a release on its channel reaches it only when somebody restarts it
by hand. The maintainer's decision of 2026-10-10 -- "no one is playing at 6am" -- is that
a board still running at 06:00 local stops itself then, and the restart is what lets the
launcher look. No push from Turnaus (the beat answer stays the interval and the silence),
no idle heuristics beyond the one guard below.

**The rule** (`src/utils/scheduled_stop.hpp`, pure, driven with a fake clock by
`testers/i1797_schedule_check.cpp`). Local time by the machine's zone, through the same
`std::localtime` the log's timestamps use. A detector started before 06:00 is due to stop
at 06:00:00 that day; one started at or after 06:00 waits for the next day's 06:00, so the
board the launcher starts again at 06:00:xx does not stop twice. The log says when the stop
is due as the loop starts (`I1797 SCHEDULED RESTART armed: due at 2026-10-12 06:00 local`).

**When the start is taken (turnaus#1885).** "Started" is the moment the *program* started:
`kProgramStartedAt` in `scorer.cpp`, read as the program loads -- before the cameras are
opened and before the constructor's calibration, LOOK AGAIN included, has taken a single
look. The schedule is still *armed* where the loop starts, from that instant, and the line
says both (`due at 2026-10-17 06:00 local, the first 06:00 after this program started at
2026-10-17 05:54`). So a board started before 06:00 is due at 06:00 that day however long
it takes to calibrate, and **a board still calibrating at 06:00 stops too**: calibration
does not poll the schedule (it is bounded -- 31 looks, a few minutes at most), so the
stop that has passed meanwhile is met at the loop's first poll, and the arming line adds
`already past, because calibrating took this start beyond it`. A board that has only
calibrated has published no dart and holds no round, so the guard cannot hold it; a blind
board polls from its vigil every 200 ms the same way. Until #1885 the start was the
moment of arming, after calibration: device/2 on 2026-10-17 started at 05:54:04, slept in
the middle of an orientation, calibrated at 13:41 and was armed `due at 2026-10-18 06:00`,
so the release offered the day before was not looked for. `testers/i1885_check.sh`
(`1885-armed-at-start`) measures it in the dev binary on `rig-20260918` with the injected
clock at 06:00 minus one second as the program starts (stop at 06:00 before any `SCORE:`,
exit 60) and at 06:00:01 (no stop, exit 0), and `--mutate-arming` puts the old arming back
on a copy of the tree and goes red.
**The one guard**, said in the log each time it fires: a dart published in the last ten
minutes, or a round the board has not yet seen taken out (a `SCORE: <x>` with no
`SCORE: END` after it), postpones the stop to the next ten-minute mark --
`I1797 SCHEDULED RESTART postponed to 06:10: a dart was published 240 s ago, inside the
10-minute guard` -- and again to 06:20 if the board is still busy then. The two facts are
written in `Scorer::sendResult` beside the `SCORE:` line itself. When the board is quiet
the log says `I1797 SCHEDULED RESTART at 06:00: the launcher looks for an update and starts
the board again` and the loop leaves by the flag SIGINT and SIGTERM set (#825), so the
shutdown is the ordinary one -- the announcement withdrawn, the score socket joined,
#1787's final log post and `TURNAUS: client stopped` -- and the only difference is the
exit status.

**Exit code 60** (`scheduled_stop::kExitCode`, `Scorer::kScheduledStop`, the launcher's
`kScheduledStop`: one constant, one header, both programs). Above 0 and below 128; away
from 75 (`kCouldNotSee`) and 78 which the detector already returns, from the sysexits
range 64-78 generally, from the launcher's own 40-42 so a Task Scheduler reader is never
looking at the child's number, and from 124-127 which `timeout` and the shell use. The
launcher writes it into `update\state.txt` as `last_ending=scheduled`; `endedBadly()`
does not name it, it counts against nothing, and `decideMoment()` answers
`Moment::Scheduled` -- MAY check -- at any gap, two seconds included, with its own
sentence in both languages. A `cleanly` stop two seconds old is still `QuickRestart`.

**The launcher starts it again.** `carry()` (`src/launcher/launcher.hpp`) goes round once
more after a `scheduled` ending and only after that one: it says the ending in the window,
reads the state, looks (installing or rolling back exactly as #1306), and starts the
detector with the same arguments. A detector that comes back `scheduled` again inside a
minute of the start that followed a scheduled stop is a bug in the rule, not a day: the
launcher refuses to follow it, says so, and exits 43 (`kScheduledNotFollowed`).
`testers/i1797_carry_check.cpp` measures this against a real child (`i1797_stub`, exit 60
once and 0 the second time): two starts, identical `argv`, one manifest request between
them while the state file says `scheduled`, the sentence said; a clean ending from the
same state is one start and no look, byte for byte #1303's. Under systemd the unit's
`Restart=always` would do the carrying (#1796, the Pi; not this issue).

**The pin.** `OD_SCHEDULED_RESTART=off` is the only way to keep a board from stopping at
six: it is read once at start like the other `OD_*` pins and says so in the log
(`OD_SCHEDULED_RESTART=off is set: this board does not stop itself at 06:00 ...`). It is
for a rig under a replay and for a tester with a long clock: `testers/i1555_run.sh`
defaults to it and forwards it, because the bakeoff runs unbounded in a container whose
zone is UTC and a gate crossing 06:00 UTC (09:00 in Helsinki) would otherwise measure a
replay that stopped at a ten-minute mark. Any other tester that runs the detector unbounded
past six in the container's zone wants the same line. `OD_SCHEDULED_CLOCK=<unix seconds>`
is test-only and is an injected clock for the rule alone: the rule's clock reads that
instant as the program starts (since #1885; before it, when the schedule was armed at the
start of scoring) and advances with the steady clock from there, the log's own timestamps
stay the machine's, and nothing deployed sets it.

**Measured on this box, 2026-10-11** (`testers/i1797_replay.sh`, `mocks/rig-20260918`, the
dev binary built with `-j2` in a 3 GB container in 339 s, `--cpus=2`, the container at
23:xx UTC). The pure checks first: `1797-scheduled` PASS in 30 s (40 checks on the rule and
the launcher's side, 24 on the re-carry, 0 failed); `--mutate-clock` (`kStopHour` 7) turns
16 of the 40 red, each naming the hour (`06:00:00 stops (answered NotYet, due 07:00:00)`);
`--mutate-ending` (the `kScheduledStop` branch of `endingOf()` deleted) turns 2 of 40 and
11 of 24 red (`exit code 60 is Ending::Scheduled (got faulted)`, `fetch_manifest called 0
times`, `kScheduledNotFollowed (41)`). Beside them, unedited: `1303-launcher` PASS 60 s,
`1306-install` PASS 35 s, `1305-manifest` PASS 35 s, `1383-blind-end` PASS 223 s.
Then the replays. **Control** (pin unset, the real clock): the schedule armed with `due at
2026-10-11 06:00 local`, no stop, the replay ran to `END OF FOOTAGE` and exited 0 with
24 `SCORE:` lines (25, 25 and 25 on three earlier runs of the same binary under a heavier
host load; the replay pace moves with the box, #1683). **Forced** (`OD_SCHEDULED_CLOCK`
= 05:59:58 UTC, paired to a closed loopback port so the client runs): the schedule armed
at `23:18:50.594` with `due at 2026-10-10 06:00`, and at `23:18:52.611` -- two seconds
into scoring, before any dart -- the log reads, in this order: `I1797 SCHEDULED RESTART
at 06:00: the launcher looks for an update and starts the board again`, `Scorer stopped`,
`TURNAUS: log upload: 0 bytes of /run1797/forced.log acknowledged by the server this run`,
`TURNAUS: client stopped. queued=0 delivered=0 ...`, `WebSocket service stopped`; exit
code 60. Two earlier forced runs with the clock set 40 s and 20 s after the arming met the
guard instead -- the first dart had landed 3 s and 1 s before -- and said `I1797 SCHEDULED
RESTART postponed to 06:10: a dart was published 3 s ago, inside the 10-minute guard`, then
ran to the end of the footage and exited 0: the guard measured live, the stop not.

**The overnight measurement on the rig is the maintainer's**: a board left running
overnight restarts at 06:00, the log shows the sentence, `update\state.txt` shows
`scheduled`, and the new run's first lines name the version Turnaus offered. Not yet done.

## A Pi updates through the launcher (turnaus#1796)

**The decision** (the maintainer, 2026-10-10): a Raspberry Pi board updates the way a
Windows board does -- the same launcher, the same signed manifest, the same
rename-never-overwrite and the same rollback -- from the release Turnaus's publish button
offers the board's channel. Not apt: no apt repository exists and nobody is going to
maintain one, so until #1796 every Pi was updated by somebody with a terminal running
`dpkg -i`. ADR-0077's scope note ("a Linux board updates through apt or by hand") and
ADR-0083's door 2 are amended on the Turnaus side by number from this issue's report.

**What runs on the board.** The `.deb` carries two binaries in `/usr/local/bin`,
`opendartboard` and `opendartboard-launcher` (`Makefile`, `deb`; `CMakeLists.txt` builds
the launcher target on both platforms since #1796 -- the same `src/launcher/main.cpp`,
nlohmann and the detector's own httplib transport, `src/update/p256_verify.hpp` for the
signature in place of CNG, no OpenCV). The unit's `ExecStart` execs the launcher where it
exec'd the detector (`templates/opendartboard.service.template`): the shell still picks
the per-start log file (#1801), and every argument after the quoted script -- `--autocams`,
the mode, `--model`, `--log-file` -- passes through the launcher to the detector in order,
untouched (`command_line.hpp`; measured by `testers/i1796_inside.sh`, which diffs the
stub's argv against the list it was given). `NotifyAccess=all` where it was `main`,
because the main process is now the launcher and the detector's own `Status:` line (#1383)
would otherwise be dropped. `systemctl status opendartboard` shows the launcher as the
main process and the detector as its child.

**Where the launcher keeps what -- never in `/usr/local/bin`.** The two files there are
dpkg's, and a launcher that renamed one into `update/previous` would leave `dpkg -V`
complaining for ever and a later `dpkg -i` writing over its work. So the launcher's tree
is under the one directory a Pi already keeps everything in (#1660, `StateDirectory=`),
in exactly the Windows shape (`install_layout.hpp`, `layoutUnderStateDir`):

```
/var/lib/opendartboard/opendartboard              the detector the launcher installed
/var/lib/opendartboard/update/state.txt           the six facts (#1306)
/var/lib/opendartboard/update/previous/           the version that worked, kept whole
/var/lib/opendartboard/update/staging/            where an archive is unpacked
/var/lib/opendartboard/update/download.archive    the verified bytes on their way
/usr/local/bin/opendartboard                      the deb's own: read, copied, never moved
```

The launcher starts `/var/lib/opendartboard/opendartboard` when it exists and
`/usr/local/bin/opendartboard` when it does not (`programToStart()`), so a board that has
never taken a release over the wire runs the deb's detector exactly as before. The first
update COPIES the deb's detector into `update/previous` -- a copy, since the file is not
ours to move -- so the first release a Pi installs can be rolled back like every later
one (`apply_update.hpp`, step 9). `credentials.json`, `channel.json`, `cameras.json` and
`score_token` are in the same directory and nothing on this path writes them.

**The archive and its manifest.** `release.yml`'s deb job now also writes
`opendartboard-<version>-linux-arm64.tar.gz` (the detector, the launcher, `LICENSE`,
`BUILD-INFO.txt`, `models/`) and signs `manifest-linux-arm64.json` over it with the same
script and key as the Windows `manifest.json`; Turnaus serves it at
`/updates/opendartboard/<channel>-linux-arm64.json`, which is the path an arm64 build asks
(`update_check::pathFor`, `OD_UPDATE_PLATFORM`; `docs/api.md`, "The update manifest per
platform"). The job then asks the arm64 detector it just built to read that manifest at
that path and to refuse it one byte later, as the Windows job does. A tar.gz rather than a
zip because `/bin/tar` is Essential on every Debian and python3 is not promised on Pi OS
Lite: the POSIX unpack seam reads the archive's first two bytes and hands gzip to
`/bin/tar -xzf`, anything else to python3's zipfile (which is what `testers/i1306_check.sh`
has always sent it). The deb's `Depends` gains nothing.

**Installed once by hand, and never touched by hand again.** `dpkg -i opendartboard_<v>.deb`
(the deb on the release, `docs` elsewhere for the card and the pairing), pair the board,
`systemctl status opendartboard`. From then on the channel decides: the launcher looks
before a start that follows a clean stop fifteen minutes old, a bad ending, or #1797's
scheduled stop at 06:00, and a release the channel publishes is on the board the next
morning with the old version in `update/previous`. A `dpkg -i` by hand is still possible
and means "put the board on the package's version": `postinst` clears
`/var/lib/opendartboard/opendartboard` and `update/`, so the next start finds no state and
runs the deb's detector until the channel offers something else.

**The launcher under systemd.** It asks nothing: `console_prompt::isInteractiveConsole()`
is false where there is no terminal, and `testers/i1303_check.sh` measures the launcher on
`/dev/null`, an open pipe nobody writes and no stdin at all (i1796's own runs use a fifo
nobody writes and `/dev/null`). When the detector stops the launcher exits with
`ending.hpp`'s code (0, 40, 41, 42, 43) and `Restart=always` starts it again. A
`scheduled` stop (exit 60) is followed INSIDE the launcher, as on Windows (`carry()` goes
round once): one look, one restart with the same arguments, no unit restart and nothing
counted against `StartLimitBurst` -- the same code on both platforms, measured by the same
testers, which is why the Linux launcher does not simply exit 60 and let systemd carry. A
release whose detector exits at once is started twice and rolled back within the same
launcher run, so the unit sees one start where it would have seen three.

**TLS.** The manifest and the artefact are fetched by `src/communication/http_transport.hpp`,
the detector's own transport; on the base this issue was cut from the POSIX build has no
TLS (#822's note) and so refuses an https address with "this build has no TLS transport",
exactly as the detector's `--check-update` does. #1798 adds OpenSSL to that transport --
and that sentence used to end "the launcher takes the same header and needs nothing of its
own", which was false: #1798 defines `CPPHTTPLIB_OPENSSL_SUPPORT` and links OpenSSL into
the `opendartboard` target alone, PRIVATE, so a launcher built beside it compiled the same
header without TLS. `CMakeLists.txt` now gives the launcher target the same two lines under
the same `find_package(OpenSSL)`, and the configure log names both targets' answer.

**A release asset is a redirect.** The url `release.yml` signs into the manifest is
`https://github.com/<repo>/releases/download/<tag>/<name>`, which answers 302 to a signed
address on another host. WinHTTP follows that by default; httplib does not, and the first
container run of `i1796_check.sh` with a redirecting artefact host printed "The release
could not be fetched: HTTP 302." and installed nothing. The artefact fetch -- and only it --
now asks the transport to follow (`odhttp::get(..., follow_redirects)`); the bytes are held
to the signed size and digest wherever they came from (ADR-0077 §6). The harness's artefact
host redirects since, so a regression is red there.

**Measured in the container, 2026-10-11** (`testers/i1796_check.sh`, the launcher built
by this tree's `CMakeLists.txt` with `-DOD_UPDATE_PLATFORM=linux-arm64` and the fixture's
anchor, `/tmp/i1796/state` as `STATE_DIRECTORY`, the deb's detector beside the launcher
in `/tmp/i1796/bin`, the manifest fetched from the credential's `base_url`): see the
tester's own output on the issue -- first boot one request at
`/updates/opendartboard/stable-linux-arm64.json` and the deb's detector started; `v1.1.0`
installed from the tar.gz with `update/previous/opendartboard` a byte-identical copy of the
deb's and `/usr/local/bin/opendartboard` untouched; `v1.3.0` (exit 3 at once) started
twice and rolled back to `v1.1.0` in one launcher run ("Going back to version v1.1.0,
which worked" / "Palataan versioon v1.1.0, joka toimi"); `v1.2.0` stopping on schedule
followed by one look and one restart with byte-identical argv; the three config files
byte-identical throughout. `--mutate` (the suffix dropped on a copy of `src/`) turns the
pure check and the install red.

## A refused fetch is tried again, and the clock is waited for (turnaus#1900)

**Why.** Measured on the Pi 5 on 2026-10-20 (launcher 0.1.15, stable at 0.1.18): the manifest
read fine, GitHub answered **403** to the one artefact request, and the board started 0.1.15
-- all three journal lines in the same second. The same url answered 302 then 200 two hours
later. One request was the whole look, and under `Restart=always` the next look is the next
06:00 (#1797), so one refused request cost a day. The clock at that boot was 12 h 40 min
behind (no battery clock; fake-hwclock restored the last shutdown, timesyncd's first sync came
seconds after the look).

**The series** (`apply_update.hpp`, `fetchWithRetries()`). Three attempts in all, **5 s then
15 s** apart, inside the one look. Retried: nothing answered (a transport error), any 5xx,
403, 408, 429. A 429 or 503 carrying `Retry-After` waits what it says instead -- up to
20 s; one asking for more ends the series rather than being shortened. **Not retried:** a
404 (the release is not there), any other 4xx, and a 200 whose bytes are wrong -- the length
and the digest are judged once, after the series, and a second copy of wrong bytes is still
wrong. Each wait is announced as it starts, in both languages:

    Julkaisua ei saatu haettua (HTTP 403), yritetään uudelleen 2/3 5 sekunnin kuluttua.
    The release could not be fetched (HTTP 403); trying again, 2 of 3, in 5 seconds.

and after the last failure the board says when it looks next:

    The board starts version 0.1.15, the one it already had; it looks again at the next 06:00 restart, or now with --update-now.

The waits add up to 20 s (40 s at most with `Retry-After`) and each attempt's connect
timeout is 10 s, so three refusals are over inside a minute and a board stopped at 06:00 is
scoring again by 06:02. A failure does NOT re-open the quiet rule (ADR-0077 §7): the retry
lives inside the one look, the manifest read and the beat are not retried here (#1305,
#1306), and the next look is still 06:00 or a forced one.

**The clock** (`clock_sync.hpp`). Before the manifest is asked for, a launcher on Linux
looks at timesyncd's flag, `/run/systemd/timesync/synchronized` (what `timedatectl` reads as
`NTPSynchronized`). The directory present and the file absent means timesyncd is running and
has not synchronised: the launcher waits for the file, polling once a second, **for at most
30 s**, then looks either way and says which (`The clock was not yet synchronised; it was
after 4 s, ...` or `The clock was not synchronised after 30 s, so the look for updates begins
on a clock that may be wrong.`). With no wait, the clock is mentioned only when the look goes
on to fetch something (`The clock was synchronised when the look for updates began.`). No
directory -- Windows, a container, a board on chrony -- means the flag cannot be read: no
wait and nothing said. `OD_TIMESYNC_DIR` replaces the directory for a harness; set empty it
turns the wait off.

**Forcing a look by hand on a Pi.** The unit has no command line to add `--update-now` to,
so the environment carries it (`OD_UPDATE_NOW=1`, `main.cpp`):

    sudo systemctl set-environment OD_UPDATE_NOW=1 && sudo systemctl restart opendartboard && sudo systemctl unset-environment OD_UPDATE_NOW

The look happens in the restart; the unset only stops the NEXT restart being forced too.

**Measured in the container, 2026-10-20** (`testers/i1900_check.sh`, the launcher's own
`fetchArtefactOverHttp()` against `testers/i1900_server.py` via `OD_UPDATE_ARTEFACT_BASE`,
requests counted in the server's access log): 403 then 200 installed after 2 requests and
one 5 s wait; 403 x 3 -- 3 requests, waits 5 and 15, the next-look sentence, the old detector
untouched; 404 one request; 429 `Retry-After: 7` waited 7; wrong bytes one request;
503/500/200 installed at the third; 408 retried; a closed port retried; `Retry-After: 99`
ended the series at one request; 403 x 3 on the real clock took 20.0 s. The clock wait over a
directory of the check's own: no wait without the directory, none with the flag, 3 s when it
appeared at 3 s, 30 s and on when it never did. Three mutations on a copy of `src/` each go
red: a retry announced and waited for but never sent (one request in the log), `Retry-After`
ignored, 404 retried. `testers/i1796_check.sh` phase 1 now meets one 403 at its redirector
and a flag that appears 2 s into the look, and installs at the second attempt.

**Not yet measured on the Pi** -- the maintainer's, at the board. The board's launcher must
be this change's, and its detector must differ from what the channel publishes, or the look
fetches nothing. A one-shot refuser on the Pi's loopback answers the first request 403 and
redirects every later one to GitHub, and a forced look is pointed at it:

    cat > /tmp/refuse-once.py <<'PY'
    import http.server
    seen = [0]
    class H(http.server.BaseHTTPRequestHandler):
        def do_GET(self):
            seen[0] += 1
            print(seen[0], self.path, flush=True)
            if seen[0] == 1:
                self.send_response(403)
            else:
                self.send_response(302)
                self.send_header("Location", "https://github.com" + self.path)
            self.send_header("Content-Length", "0")
            self.end_headers()
    http.server.HTTPServer(("127.0.0.1", 8900), H).serve_forever()
    PY
    python3 /tmp/refuse-once.py > /tmp/refuse-once.log 2>&1 & REFUSER=$!
    ls -la /run/systemd/timesync/          # the flag the launcher reads: is the directory there?
    sudo systemctl set-environment OD_UPDATE_NOW=1 OD_UPDATE_ARTEFACT_BASE=http://127.0.0.1:8900
    sudo systemctl restart opendartboard
    sleep 30
    sudo systemctl unset-environment OD_UPDATE_NOW OD_UPDATE_ARTEFACT_BASE
    journalctl -u opendartboard --since "-2 min" --no-pager | grep -E "Kello|clock|Julkaisu|release|asennettiin|installed|already had|jo oli"
    cat /tmp/refuse-once.log               # expected: two lines, the same path
    kill "$REFUSER"

Expected: the retry sentence (`HTTP 403 ... 2 of 3, in 5 seconds`) and, five seconds later,
`Version ... was installed`. The clock half is seen at a real boot (`sudo reboot`, then
`journalctl -u opendartboard -b`), or by deleting the flag before the forced restart
(`sudo rm /run/systemd/timesync/synchronized`), which makes the launcher wait until timesyncd
next touches it or 30 s pass.

| date | launcher | detector before | requests at the refuser | journal: retry line | journal: installed | clock line | notes |
| --- | --- | --- | --- | --- | --- | --- | --- |
| *not yet run* | | | | | | | |

## The club board's 403, and a launcher that only a package moves (turnaus#2097)

**What the board said, 2026-12-09.** At 02:23:51 and again at 14:06:20, three lines in the same
second each time: the stable channel publishes 0.1.22, "The release could not be fetched: HTTP
403.", and the board starts 0.1.19. curl on the same Pi fetched the same url at 14:27.

**The download code is not the cause -- measured.** `fetchArtefactOverHttp()` and the
transport under it are byte-identical from v0.1.14 to v0.1.22 (only #1912's `Session`, which the
fetch does not use, was added). Built from v0.1.19's `src/` with OpenSSL and run on the gate PC
against the real `.../v0.1.22/opendartboard-0.1.22-linux-arm64.tar.gz`: **200, 2,515,151 bytes**.
Hop by hop: github.com is asked with `Host: github.com`, `User-Agent: cpp-httplib/0.14.3`,
`Accept: */*`, `Connection: close` and answers 302 to `release-assets.githubusercontent.com`
with an Azure SAS query (`sp`, `sv`, `se`, `rscd=attachment%3B+filename%3D...`, `sig`, `jwt`,
...); the asset host is asked with `Host: release-assets.githubusercontent.com` and answers 206
to a probe range (`Server: Windows-Azure-Blob/1.0`). Two suspicions are closed by it:

- *httplib carries `Host: github.com` across the redirect.* It does not: httplib 0.14.3
  restores the request it saved before `write_request()` added Host (`handle_request`,
  `req = req_save`). Sent on purpose, a carried Host draws **500** "Fastly error: unknown
  domain: github.com" -- not a 403.
- *httplib re-encodes the signed query.* It does write rscd's literal `+` as `%2B`. This first
  look read the asset host accepting that (206 with curl, 200 through the launcher's
  transport), and **that reading was wrong**: it was a Fastly cache HIT. See "The cause",
  below.

**The board's launcher is older than 0.1.19 -- read from its journal.** A 0.1.19-or-later launcher
(#1900) says what the clock was before a fetch, and after a 403 says "trying again, 2 of 3, in 5
seconds" and waits 5 + 15 s; the board said neither, and its three lines share one second. That
is a launcher without #1900: the Pi 5 was on launcher **0.1.15** at #1900's measurement. On a Pi
the launcher is the `.deb`'s `/usr/local/bin/opendartboard-launcher`, and the channel installs
the **detector** only (ADR-0077 §1, `release.yml`: "a new launcher is fetched by hand"). So a
board that took 0.1.16..0.1.19 over the wire still runs the deb's launcher, and #1900's retry
and clock wait -- written for a 403 at a start on this same board -- have never reached it.

**The 403 survived 0.1.22's launcher (2026-12-10, 13:54).** It waited 24 s for the clock,
asked for 0.1.23 three times, 5 s and 15 s apart, and read 403 each time; `curl -sSfL` on the
same Pi fetched the 0.1.23 `.deb` fifteen minutes later. So neither the clock nor the missing
retries was the cause.

**The cause -- measured on the gate PC, 2026-12-11.** GitHub's 302 hands the asset host an Azure
SAS query whose `rscd` is `attachment%3B+filename%3D...`: the `+` is a space, and the space is
inside what Azure signed. httplib 0.14.3's own redirect (`ClientImpl::redirect`, then
`write_request`'s `encode_url`) sends that `+` as `%2B`, a literal plus, so Azure checks
`attachment;+filename=...` and the signature does not match. In front of Azure sits Fastly
(`X-Cache: <shield>, <edge>`), and a cache HIT is answered without asking Azure, so the fault
shows only on a cold asset. Read with curl, one fresh 302 per request, first 100 bytes, on
assets nobody had asked for that day:

    v0.1.17 tar.gz   %2B (httplib's form)   403  x-ms-error-code: AuthenticationFailed  X-Cache: MISS, MISS
                     +   (curl's form)      206                                         X-Cache: MISS, MISS
                     %2B                    206                                         X-Cache: MISS, HIT
    v0.1.16 tar.gz   %2B                    403  AuthenticationFailed                   X-Cache: MISS, MISS
                     %2B                    403  AuthenticationFailed                   X-Cache: MISS, MISS
                     +                      206                                         X-Cache: MISS, MISS
                     %2B                    206                                         X-Cache: MISS, HIT

Azure's detail on the 403 was `Signature did not match. String to sign used was r ...`. That is
the board's whole history: the first launcher to ask for a release at the Helsinki edge is
refused, its retries are refused the same way because nothing warms the cache, and curl -- which
sends the `+` -- succeeds and warms it, after which the launcher's request succeeds too. That is
why every refusal was "the first request after a start", why the first look's probe (made after
curl had run on the board) read 200, and why #1900 read 403 at boot and 200 two hours later. The
same launcher binary (0.1.22's, arm64 under qemu) fetched 0.1.23 cleanly from the gate PC, whose
Helsinki edge was already warm.

**The fix.** `odhttp::perform()` no longer lets httplib follow a redirect. A GET that follows
redirects goes through `getFollowingVerbatim()`, which turns url encoding off and sends each
hop's request target byte for byte as the `Location` named it. A target it cannot send as it
stands (a space, a control byte, a relative path) is a transport error, not a guess. The
caller's headers go only to the host the caller named. `testers/i2097_check.sh` pins this: its
asset host is the cold edge, and refuses `%2B` with AuthenticationFailed as Azure does. Against
the tree before the fix the launcher read status=403, the board's symptom, and four lines went red.

**The fix against the real GitHub, measured 2026-12-11.** Built with OpenSSL in debian:12
(`runs-wt-2097b/real/probe.cpp`: `odhttp::get(..., follow_redirects=true)`, which is what the
launcher's fetch calls), on assets nobody had asked for that day:

    old transport (6eccb0c)  v0.1.14 tar.gz, v0.1.18 tar.gz, v0.1.21 .deb   403 <Error><Code>AuthenticationFailed
    new transport            v0.1.15, v0.1.19, v0.1.20 tar.gz               200, 2284380 / 2356082 / 2376612 bytes
    new transport            v0.1.14, v0.1.18 tar.gz (just refused above)   200

**What the fix does not reach.** A Pi's launcher is the `.deb`'s, so a board takes this fix
only with a hand install of a `.deb` that carries it. Until then, a board's launcher gets the
release only if somebody has already asked for that asset at the same edge.

**The one-off step for a Pi on a launcher older than 0.1.19.** Not run by #2097. Install the
current release's `.deb` by hand; it brings the 0.1.22 detector AND a launcher with #1900's
retry and clock wait, and its `postinst` clears `/var/lib/opendartboard/opendartboard` and
`update/` so the deb's detector runs ("Installed once by hand", above):

    cd /tmp && curl -fLO https://github.com/Apaiko-Oy/OpenDartboard/releases/download/v0.1.22/opendartboard_0.1.22-1_arm64.deb
    sudo apt install ./opendartboard_0.1.22-1_arm64.deb
    dpkg-query -W opendartboard && systemctl status opendartboard

## A Raspberry Pi pairs over TLS, and which builds can (turnaus#1798)

**Which builds can pair.** Pairing (`--pair`, `--pair-contest`) and every push go to an
`https://` Turnaus, so a build pairs only if its outbound transport speaks TLS
(`src/communication/http_transport.hpp`). `opendartboard --version` says which one it is,
in one line: `Turnaus transport: httplib (TLS: yes, https:// is accepted)` or
`(TLS: no, https:// is refused; #1798)`.

| build | transport | TLS | pairs |
|---|---|---|---|
| Windows artefact | WinHTTP | yes, in-box | yes |
| arm64 `.deb` from a release after #1798 | httplib + OpenSSL | yes | yes |
| a Pi built from source with `libssl-dev` installed | httplib + OpenSSL | yes | yes |
| any POSIX build where CMake finds no OpenSSL, the gate image `od-amd64:bullseye` among them | httplib | no | no: refuses the `https://` address |
| arm64 `.deb` 0.1.13 and earlier | httplib | no | no |

CMake decides at configure time and says so once: `opendartboard: TLS transport ON
(OpenSSL ...)` or `... OFF (no OpenSSL found)`. A build without TLS refuses an `https://`
address with `this build has no TLS transport (httplib) and will not downgrade an https://
address to plaintext` and never sends the code or the token in clear. `apt-packages.txt`
carries `libssl-dev`, so the release's `build-deb` job (debian:12, arm64) links OpenSSL;
the package `Depends` on `libssl3`.

**Measured on a Pi 5 2 GB, Raspberry Pi OS Bookworm, 2026-10-11.** The 0.1.13 package
refused `--pair` with the line above. A source build of `issue-1798` reported `TLS: yes`,
`ldd` showed `libssl.so.3` and `libcrypto.so.3`, `--pair` with a fresh club code paired as
device 1 and wrote the credential, and the service's next start logged `pushing to
<host> over httplib (TLS)`. A code forty minutes old was refused with 422, which is the
server's ten-minute expiry, and shows the request reached Turnaus over TLS. The same board
reached 84 °C during calibration without a cooler.

## A Pi with no network sets itself up from a phone (turnaus#1849)

`opendartboard-setup` (`src/setup/`, its own unit, shipped and enabled by the `.deb`) is the
board's half of ADR-0083: five failed looks at the network in one boot, counted in
`/var/lib/opendartboard/join-attempts`, raise the access point `Turnaus-XXXX` at
`10.42.0.1`; `GET /setup` and `POST /setup {ssid, passphrase, pin}` on port 80 take the
club's Wi-Fi and a pairing code; the board joins through NetworkManager and spends the code
with `opendartboard --pair <pin> --keep-device`, which presents the board's current token so
Turnaus keeps the device and rotates it (turnaus#1848).

**Measured, with no radio** (`testers/i1849_check.sh`, 2026-10-14, 44 s wall): the decisions
in `setup_machine.hpp` with NetworkManager and the pair call faked -- the count across five
separate processes, a new boot starting it again, the scan taken before the access point,
GET's four keys and no secret in them, nine malformed bodies refused 422 with nothing
changed, the success path in order (drop, join, pair, restart the detector) and the four
failure paths each deleting the new connection and raising the access point again -- and the
pair path against an in-process devices door: the Bearer token presented, a rotated token
kept, the file byte-for-byte on a 422 or on an answer for another club. `testers/
i1659_deb_check.sh` measures the third unit installed, enabled, verified and removed.

**Not measured: everything that touches NetworkManager.** The build image carries none, so
`nm_platform.hpp`'s nmcli lines -- the shared-mode access point and whether `10.42.0.1` is
really the address the phone reaches, `--rescan yes` on a Pi Zero 2 W's one radio, a wrong
passphrase's exit status, how long a join takes -- have never run. The record of a real run,
a fresh card to a paired board, belongs here and is the maintainer's at the board:

| date | card | release | N looks to the access point | address | setup to paired | notes |
| --- | --- | --- | --- | --- | --- | --- |
| *not yet run* | | | | | | |

## A session read back: the truth line, the log and the fault classes (turnaus#1789)

What the board posts (#1787) Turnaus keeps per dart beside the thrower's corrections and
exports per board-day as a **truth line** (turnaus#1786), with the day's uploaded log
beside it. `testers/i1789_truth_census.py` reads both back on this side: it recounts the
four counts the desk shows, prints every corrected dart with its log window, and names
each one's fault class. The server's counts are the authority; this is the independent
recount, so the two can be compared.

**Fetching a session.** A Platform Operator issues an operator token on the Turnaus
operator desk (turnaus#1790; it holds the one ability `operator:boards.read`). With it,
for a board's `kind` (`device` or `casual`), its id and the Finnish calendar day:

    TOKEN=...   # the operator token, shown once when it is issued
    BASE=https://<turnaus host>/api/v1/operator/boards/device/<id>/2026-10-10
    curl -fsS -H "Authorization: Bearer $TOKEN" "$BASE/truth-line" > truth-line.txt
    curl -fsS -H "Authorization: Bearer $TOKEN" "$BASE/log"        > log.txt
    curl -fsS -H "Authorization: Bearer $TOKEN" "$BASE"            > day.json   # the server's own counts
    curl -fsS -H "Authorization: Bearer $TOKEN" "$BASE/frames/<reference>/<camera>" > frame.png

Any credential but an operator's answers 404 there and a revoked token 401. The script
reads files, never the network; run it in the image (no host python3 on the box):

    docker run --rm --network none -v "$PWD":/app:ro -w /app od-amd64:bullseye \
      python3 testers/i1789_truth_census.py --truth truth-line.txt --log log.txt

**The format it reads is Turnaus main's, and it reads it by name.** The header is
`# turnaus truth line v1 board=<kind>/<id> day=<day> zone=Europe/Helsinki`, then
`# <columns>`, then one space-separated line per dart, `-` for anything not said. The
columns are `BoardSession::COLUMNS`: `reference published alternative corrected picked
path flagged degraded candidates cameras crossing_deg sigma_mm margin_mm wire_kind agreeing
lone_wire_mm ring_wire_mm radius angle bounced outcome corrections posted_at`. `degraded`
was added after `flagged` while the header still said v1, so the field order is taken from
the export's own columns line and never by position; a column the script needs that is not
named, a dart line whose field count is not the columns line's, a `picked` that is not one
of `App\Autoscoring\Pick`'s (`alternative published candidate typed removed turn`) or a
`path` that is not `geometry`/`vote`/`-` is refused with exit 3, naming the line, and
nothing is counted. Sectors are #821's grammar (`None` is a miss, `25` and `Bull`).

**What each count means** (`I1789 COUNT path=<geometry|vote|unknown|total>`). A dart is
counted by its last correction, which is what `picked` carries (Turnaus's
`BoardSession::countOf`):

| count | the dart | what it says |
|---|---|---|
| `alternative` | flagged, corrected to the board's alternative | the flag worked |
| `candidate` | flagged, corrected to another of its candidates | the flag offered the wrong coin, the payload held the right one (#1782's shape) |
| `typed` | flagged, corrected to something offered nowhere | the flag offered the wrong coins |
| `unflagged` | not flagged, corrected to anything | nothing warned |
| `removed` | the dart was never there | a phantom (#1781); in none of the four |
| `undone` | the last correction put back what was published | no correction at all |
| `turn` | a Casual turn's total was corrected | names no dart; in none of the four |
| `corrected` | any correction at all | the desk's figure |
| `false_flag` | flagged and its published score stood | `false_flag_rate` is it over `flagged` |

**An inferred dart is no detection (turnaus#1537).** Turnaus appends one column, `inferred`,
LAST to the truth line (24th, after `posted_at`): `1` on a dart the board published without
seeing it (`OD_VISIT_FILL=on`'s MISS, posted with `path` `inferred`), `0` on a measured one.
The script reads it by name; a line without it (an older server, every session saved before
it) is all measured, and the four sessions in `sessions/` census exactly as they did, plus
`I1789 INFERRED column=absent posted=0`. Inferred darts are in no `COUNT` line, `total`
included, as Turnaus keeps them out of its four counts; they are counted apart on the same
keys as `I1789 INFERRED column=present ...` (`# expect count inferred` holds it), and a
correction standing on one prints `I1789 INFERRED-DART` and gets no fault class. A value
other than 0/1, `path` and `inferred` disagreeing, or `path` `inferred` on a line with no
column is refused with exit 3. `1789-truth` steps 11-13 hold both header shapes (1.8 s in
all on 2026-10-14).

**The join.** The client prints every accepted push as `TURNAUS: <OUTCOME> <body>`, and the
body carries the dart's `reference`. The dart's window is its `SCORE:` line (the nearest
before the push whose sector is the published one) back to the previous `SCORE:` line, and
the script prints its `SCORE`, `UNCERTAINTY`, `Geometric score`, `Consensus score` /
`No consensus`, `LONE-WIRE`, `RING-WIRE`, `BOARD` and `I1707 RIM CARRIED` lines and the push
line. A corrected dart whose reference is not in the log is printed `I1789 ABSENT`, never
dropped. `I1789 PICK-DISAGREES` names a dart whose `picked` is not what Turnaus's
`DartCorrections::picked` would decide from the sectors.

**The fault classes**, from the account, the first that holds winning:

| class | issue | holds when |
|---|---|---|
| `turn-total` | #1786 | `picked` is `turn`: a Casual turn's total was corrected, which names no dart, so no fault class is claimed; the `why` says what the account alone would have called it |
| `phantom-takeout` | #1781 | the dart's SCORE line is within 2.0 s of a `SCORE: END` -- needs the log, because the truth line carries no END |
| `reread-after-takeout` | #1820 | a removed dart whose SCORE `Position` is within 12 px of a dart of the visit the END before it closed, no END between -- needs the log |
| `phantom-unplaced` | -- | any other removed dart: never there, and nothing here says why; a removed dart is never put in a wire class |
| `miss-for-a-dart` | #1821 | published a miss (`None`) and corrected to a sector |
| `rim-one-tip` | #1707 | a lone vote reading (`agreeing` 1) published a double, or was corrected to a miss |
| `corner` | #1782 | a geometric solve within its own `sigma_mm` of a ring wire AND a wedge wire (the account's margin for one, the other from `radius`/`angle` on the 170 mm model) |
| `two-line-wire` | #1766 | a two-camera geometric solve within its own `sigma_mm` of the wire it names |
| `three-line-wire` | -- | the same with three or more cameras: the flag's own case, not a fault |
| `lone-beyond-sigma` | #1822 | a lone vote reading corrected across a wire it was more than 5 mm clear of |
| `ring-wire` | #1773 | a vote reading, lone or consensus, within 5 mm of a ring wire |
| `lone-wedge-wire` | #1628 | a lone vote reading within 5 mm of a wedge wire; the nearer margin decides against `ring-wire` |
| `unflagged-geometric` | #1556 | a geometric solve published unflagged and corrected |
| `unclassified` | -- | the honest default |

The vote classes read `ring_wire_mm` / `lone_wire_mm` where the board posted them, and
otherwise the same margins from `radius`/`angle` on the 170 mm model (no wedge wire inside
the 25's wire), marked `(model)` in the `why`: casual/17's build posted neither for any of
its 526 darts. Which wire a correction crossed is read from the two sectors -- the number
changed is a wedge wire, the ring letter a ring wire.

The 2.0 s is #1789's own figure; #1781's phantoms were 0.74 s before and 0.98 s after their
END. The 5 mm is #1628's lone-reading sigma, which #1773 reused for ring wires.
The 12 px is #1819's: casual/20's two re-reads sat 0.0 and 9.2 px from the darts they
repeated.

**The first two real sessions (#1819).** Before #1819 the census left 33 darts
`unclassified` (24 on casual/17, 9 on casual/20). Twenty-two were darts of a corrected
Casual turn -- a correction that names no dart -- and the census had also put 34 more such
darts into fault classes, 14 of them in `unflagged-geometric`. Four were removed darts
(and five more removed darts sat in wire classes). Seven were real corrections: two
`miss-for-a-dart`, two `lone-beyond-sigma`, one `three-line-wire`, and one each for
`ring-wire` and `lone-wedge-wire` that casual/17's missing margins had hidden. After it:

| board | turn-total | phantom-takeout | reread | phantom-unplaced | miss | rim-one-tip | corner | two-line | three-line | lone-beyond | ring-wire | lone-wedge | unflagged-geo | unclassified |
|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|
| casual/17 | 31 | 0 | 0 | 6 | 1 | 2 | 3 | 4 | 0 | 2 | 1 | 1 | 0 | 0 |
| casual/20 | 25 | 0 | 2 | 1 | 1 | 2 | 2 | 4 | 1 | 0 | 1 | 2 | 1 | 0 |


**The reference set: 2026-10-10 (build 2b56b48).** `testers/fixtures/i1789/` holds the
session as a hand-written truth line of 25 darts and a log excerpt written from the lines
the issues quote: the live logs are not on this machine, and 2b56b48 predates the account,
so the fixture is what a board posting the account would have exported for the darts
#1707, #1773, #1781, #1782 and #1783 describe; the header of each file says what is
recorded, what is computed and what is invented. Its census:

| path | posted | corrected | alternative | candidate | typed | unflagged | removed | flagged | false flags |
|---|---|---|---|---|---|---|---|---|---|
| geometry | 3 | 2 | 1 | 1 | 0 | 0 | 0 | 3 | 1 |
| vote | 22 | 11 | 0 | 0 | 0 | 9 | 2 | 0 | 0 |
| total | 25 | 13 | 1 | 1 | 0 | 9 | 2 | 3 | 1 |

| time | thrown | published | class |
|---|---|---|---|
| 15:39:23 | miss | S20, lone, radius 0.562 (absent from the excerpt on purpose) | rim-one-tip (#1707) |
| 15:51:49 | S19 | T19, lone, 3.1 mm from the treble's inner wire | ring-wire (#1773) |
| 16:06:25 | S1 | OUTER, lone, 2.3 mm from the bull's wire | ring-wire (#1773) |
| 16:20:06 | S16 | D16, lone, radius 0.9615 | rim-one-tip (#1707) |
| 16:21:11 | miss | D3, lone, radius 0.998 | rim-one-tip (#1707) |
| 16:24:24 | S3 | MISS, no reading | unclassified (#1781 notes it, one instance) |
| 16:24:28 | -- | D11, removed, 0.74 s before the END | phantom-takeout (#1781) |
| 16:24:30 | -- | S2, removed, 0.98 s after the END | phantom-takeout (#1781) |
| 16:28:35, 16:28:37 | miss, miss | D18, D18, lone, radius 0.999 / 0.990 | rim-one-tip (#1707) |
| 16:38:53 | S19 | T3 flagged S3, two lines, 0.6 / 1.8 mm across 5.3 mm | corner (#1782) |
| 16:47:22 | BULL | OUTER, two cameras, 0.5 mm from the bull's wire | ring-wire (#1773) |
| 16:49:15 | S20 | S1 flagged S20, two lines, 2.1 mm across 5.1 mm | two-line-wire (#1766) |

The session has no instance of `lone-wedge-wire` or `unflagged-geometric` (#1773 records
every unflagged geometric solve of the day right); the self-test holds those two rules on
hand-built accounts, not on session data.

**Measured (`testers/run_all.sh 1789-truth`, 8.4 s on 2026-10-11 with #1819).** The
self-test (35 cases); the fixture, now with ten more real rows from the two sessions and
twenty more real log lines, against its header's 36 expectations; and five mutations, each
predicted first (two more are #1817's, below, and two #1819's: casual/20's 00:57:20.921 END
struck moves exactly the two re-reads to `phantom-unplaced`, and the first re-read's
Position moved 13 px moves exactly that one):
the 16:49:15 dart's `picked` moved from `alternative` to `typed` turns exactly
`geometry.alternative`, `geometry.typed`, `total.alternative` and `total.typed` red and
`PICK-DISAGREES` names it; `degraded` struck from the columns line is refused on the first
dart line (23 fields where the columns line names 22) with no count printed; the 16:24:29
END struck from the log moves exactly the two phantoms, to `phantom-unplaced` (before
#1819, to `rim-one-tip` and `ring-wire`: a removed dart is no longer put in a wire class).

## A dart on the surround does not vote (turnaus#1505), and visit 6 re-measured (turnaus#1864)

#1505 measured that a tip on the surround reads `MISS` and does not vote (`may_vote = tip_found
&& score != "MISS"`), and refused letting it vote (`OD_SURROUND=votes` is the pin that
re-measures the refusal). Its census held one on-board error: rig-20260918's visit 6, thrown
`miss, 7, 2`, publishing `S7@0.70` for the miss, read as a parallax phantom (camera 1 at
215 mm on the surround, camera 3 at 150 mm inside the board). `1505-surround` asserted that
census and went red when #1682 lowered `OD_SPIKE_THRESHOLD` from 0.011 to 0.006.

Measured 2026-10-26 on fork main bf98151 with the row's pins (`OD_MOTION_CLOCK=capture`,
`OD_WINDOW_UNIT=cycles`), `OD_SPIKE_THRESHOLD=0.011` alone brings the `S7@0.70` back (triage restored each candidate
alone on d7494fa: `OD_LONE_CAMERA=off` and `OD_FLAG_SIGMAS=off` move nothing, and #1855's rule
runs only under `OD_RIM_FALLBACK=on`, which main leaves off). The edge probe's darts, by cycle:

| | darts | visit 6 | visit 7 |
| --- | --- | --- | --- |
| 0.011 | 20 | `S7@0.70` (1439), `S2@0.70` (1468) | `S5` (1617), `S20` (1647), `MISS@0.50` (1653) |
| main, 0.006 | 21 | `MISS@0.50` (1386), `S7@0.70` (1439), `S2@0.70` (1468) | the same three |

**The 21st dart is visit 6's miss, and it is real.** At 0.006 the miss opens its own event at
cycle 1386 (the arrival #1587 found on the footage); no camera finds a tip and it publishes
`MISS` by default. At 0.011 it opens none, and the event at cycle 1439 is the thrown 7: camera
3's tip there is (488,457), the pixel it reports for the 7 at the same cycle on main, and
camera 1's 215 mm tip is the miss, still in its difference because no event had taken it. So
the `S7@0.70` #1505 called a phantom was the 7, correct, published in the miss's slot --
#1504's misalignment, not a wrong score. Visit 7's third (cycle 1653, no tip, `MISS@0.50`) is
in both runs and is not #1682's; it is the throw the ground truth says cannot arrive, which
`i1535_inside.sh` records as a real 20 beside the second.

The refusal still holds, on a different dart: under `OD_SURROUND=votes` main's visit 6 reads
`MISS, S7, MISS` -- the pin has nothing left to repair, and camera 2's surround reading of the
correct 2 (radius 1.23) carries it to `MISS`. The row now asserts `MISS, S7, S2` and that
pinned result.

## Real-time replay (turnaus#1683)

A file source hands over the next frame whenever the loop asks, so the bakeoff never
drops a frame, whatever each cycle costs. A camera runs at 30 fps whatever the loop does,
and a read gets the newest frame (OpenCV's Media Foundation reader keeps one sample). A
loop slower than 33.3 ms skips frames on the rig, and never on a file.

`OD_REALTIME_REPLAY=on` (`src/utils/capture_realtime.hpp`) plays each file as a camera.
One thread per file decodes frames and publishes each one at its presentation time on
the wall clock. `read()` takes the newest published frame, and blocks only when it has
already taken that frame. The clock starts at the first scoring read. Calibration reads
one frame per read as the bakeoff does, so both calibrate on the same pictures, and
the player throws once the board is ready, as live. Every read logs `I1683RT` with the
frame each file gave, the frames it skipped, `proc_ms` (loop time since the previous
read) and `wait_ms`. The `DEBUG_VIA_VIDEO_INPUT` sleep is not slept under it.
`testers/i1683_realtime.sh` runs `mocks/rig-20260929` this way, with timers on wall time
and the opening window. `testers/i1683_visits.py` tables the darts against the truth.

It is not a camera in three ways:
- the exposure and noise are the recording's;
- a V4L2 device on Linux queues four buffers and hands over the oldest, not the newest;
- h264 decoding uses the same cores as the loop.

**Measured 2026-09-29 on rig-20260929, `--cpus=2`, host load 3.6-12.5.** Cycles took a
median of 22-50 ms.
- **Main (ac184ca + this):** 29 of 33 landed darts published in each of 3 runs, the same
  four the capture clock loses on main's census (one each in visits 5, 6 and 11, and
  visit 12's D14).
- **#1680's switches** (`OD_SPIKE_THRESHOLD=0.006 OD_LONE_CAMERA=on`): 33 of 33 in each
  of 3 runs.

So at these cycle times, real time loses nothing the capture clock keeps.

The losses come when a cycle gets slow. Two narrowed runs on main:
- `--cpus=1`, host load 7.6-18, 1000 cycles covering the whole clip: median 200 ms a
  cycle, 17 of 33 landed darts published and 4 right.
- `--cpus=0.5`, 700 cycles through visit 6: median 285 ms a cycle, 10 of 18 landed darts
  published.

The windows are counted in **cycles**, not milliseconds:
- motion settle, `stability_frames=15`;
- the exposure hold's stillness, `exposure_frames=10`;
- the dart window, `stability_frames=6`.

The cooldown is counted in wall milliseconds (1000). So one dart's event lasts about
22 cycles: 0.7 s at 33 ms a cycle, and 6 s at 285 ms. On this fixture darts land 1.8-2.1 s
apart. Once a cycle takes more than roughly 85 ms (an estimate from those figures, not
measured as a threshold), the next dart lands inside the
previous dart's event and window. The two darts become one window: one publication, often
with a wrong score, and one dart lost. The `Processing: N ms` on a `SCORE:` line is that
per-cycle time, and a live log can be read against it.

## Detection windows in milliseconds (turnaus#1685)

Since #1685 the windows are lengths of the motion clock (`od_clock::now_ms()`), not
counts of cycles, so a window lasts the same time whatever a cycle costs. Each default is
the old count times the rig's 33.3 ms:

| window | was | now | why this length |
|---|---|---|---|
| motion settle (`motion_processing` `stability_ms`) | 15 cycles | 500 ms | half a second of quiet board, what the settle always asked for on the rig |
| exposure stillness (`exposure_ms`) | 10 cycles | 333 ms | the stretch #1646 measured an exposure walk against |
| exposure hold cap (`exposure_hold_ms`) | 90 cycles | 3000 ms | the "3 s at 30 fps" the hold was written as |
| dart window (`dart_processing` `stability_ms`) | 6 cycles | 200 ms | the settled board averaged over a fifth of a second |

- **How a cycle is counted.** A cycle's span is its `now_ms()` minus the previous cycle's.
  A window is reached on the cycle where what is still missing is less than half of that
  cycle's span (`od_clock::window_reached`: `2*elapsed + span >= 2*window`). So a window
  ends on the cycle nearest its length.
- **Why the capture clock is unchanged.** On the capture clock, N cycles span N x 33.3 ms,
  ±1 ms from the footage's integer positions. N-1 cycles fall 16 ms short. So each window
  is exactly its old count there, by construction.
- **A cycle longer than a window** makes that window one cycle: a window always holds the
  cycle it opened on. The exposure history always keeps at least two levels, because a
  span of one level is 0.
- **On a 200 ms cycle,** the settle is 2-3 cycles and the dart window 1 cycle, so the dart
  window averages one frame rather than six.
- **The pin.** `OD_WINDOW_UNIT=cycles` pins the counts. `testers/i1555_run.sh` forwards it.
- **Testers that replay files on the wall clock pin it (turnaus#1688).** A file replay runs
  as fast as the box allows, so on the wall clock a millisecond window spans however many
  cycles the box ran, and event counts move with load. `1535-rereport`, `1646-exposure` and
  `1339-denominator` set `OD_WINDOW_UNIT=cycles`. `OD_MOTION_CLOCK=capture` is a different
  pin: it moves every other motion-clock length as well, the four timers the next paragraph
  names. #1688 wrote here that it "is not the pin" because 1535's capture-clock probe had
  found no darts. That reading was of a clock stuck at 0, not of the capture clock: the edge
  probe did not wind `od_clock` (the #1838 paragraph below). Whether a stuck clock alone
  explains "no darts" is not something today's tree reproduces, and #1863 measured rather
  than assumed it: its mutation proof ran the spread census with `advance` planted out, and
  on `motionMs=0` it scored the same 21 darts and 63 readings as wound, because with the
  windows pinned to cycles those four timers decide no dart on this fixture. So the no-darts
  reading belonged to that tree and that probe; what the rows refuse now is the unwound
  clock, by name. Re-measured on 2026-10-14 with the wound probe (turnaus#1863), under
  1535's own motion pins, the capture-clock replay found the same 19 darts as the wall-clock
  one, vote for vote, camera for camera and cycle for cycle, and `1535-rereport` runs on
  that pin now. Testers that call `processDartState` directly with `stability_frames = 1`
  (1348, 1355, 1518, 1552) also set `stability_ms = 0`, so one call is one window in either
  unit. The pin does not make a file replay deterministic: which frame a cycle reads still
  depends on scheduling. Over three runs with the pin, 1339's rig counted 27 events over its
  board every time and 23 or 24 over the frame.
- **The window pin leaves the motion timers on the wall (turnaus#1838).** The cooldown
  (1000 ms), the spike window (`spike_window_frames * 50` ms), the safety timeout
  (10000 ms) and the body-window vote's `sinceEndMs` are lengths of `od_clock::now_ms()`,
  not windows, so `OD_WINDOW_UNIT=cycles` does not touch them and on the default motion
  clock they are wall time. A probe that replays the clips itself
  (`i1492_tip_probe.cpp` and its siblings) reads frames in order, so scheduling cannot
  change which frame a cycle sees; those timers are the only load-dependent input left in
  it by reading. Until #1838 such a probe could not run on `OD_MOTION_CLOCK=capture`
  either: only the detector's capture seam winds `od_clock::capture_ms()` and
  `cycles()`, so a probe's capture clock read 0 for the whole replay.
  `testers/replay_clock.hpp` winds it as the seam does; `i1492_tip_probe.cpp` calls it,
  `1492-tips` pins `OD_MOTION_CLOCK=capture`, and `1838-replay-noise` replays the rig
  quiet and under load on that pin and asserts identical darts. #1838 ended this
  paragraph with "the other probes (`i1490`, `i1493`, `i1505`) do not wind it yet"; since
  turnaus#1863 they do, and every row that replays through one of them --
  `1490-spread`, `1493-rays`, `1505-surround`, `1535-rereport`, and `1494-figure` beside
  `1492-tips` -- pins `OD_MOTION_CLOCK=capture` and asserts that the clock was wound.
  Measured 2026-10-14 on a quiet box, before and after: not one of them published a
  different dart, camera reading or figure on the capture clock than on the wall clock
  (the spread and pose censuses 63 readings each, identical; the edge probe 21 darts under
  1505's pins and 19 under 1535's, identical vote for vote and cycle for cycle; 1494's four
  arms 63 readings apiece, byte-identical, so no arm of its 2x2 moves on the capture clock),
  so the pin moved no figure and only took the box's load out.
  What the unwound clock had been doing was in the probes' own log all along: every
  `I1646 EXPOSURE HOLD` line read `cycle=0` for the whole replay and its `held_ms` was
  wall time (78 ms for a four-cycle hold); wound, the same hold reads `cycle=362
  held_ms=133`, four frames at 33.3 ms.
- **1339-denominator also pins `OD_SETTLE_EXPOSURE=off`** (the motion before #1662). On its
  scaled clip the exposure hold cuts the small board's events from 33 to 19-20 and leaves
  the frame arm at 21-22, which inverts the comparison the tester makes. That is a finding
  about the hold on a small board, reported in #1688.

## A Windows board stays awake while it runs (turnaus#1886)

**What happened.** Device/2's log of 2026-10-17 jumps from `[05:54:22.577]` to
`[13:40:59.470]` inside one two-second camera-orientation step, then finishes the step as
if no time had passed: the PC was asleep, not the detector slow. Until this section nothing
in the detector asked Windows otherwise, so the power plan could sleep a board mid-evening
as well as overnight; a sleeping board stops beating, its Station reads `silent`, the next
darts go unscored, and #1797's 06:00 stop never runs because nothing is running at 06:00.
Whether the 04:07 ending of the night before was the same sleep is the maintainer's to read
in device/2's Event Viewer (System: Kernel-Power 42/107, Power-Troubleshooter 1 and its wake
source, User32 1074) -- not measured here.

**What a Windows board does now** (`src/utils/keep_awake.hpp`). Before the cameras open and
calibrate -- the step device/2 slept in -- `main` takes a `keep_awake::Request`, which calls
`SetThreadExecutionState(ES_CONTINUOUS | ES_SYSTEM_REQUIRED)` on the thread that runs the
scorer, and lets it go with `ES_CONTINUOUS` after `~Scorer` (Windows also lets go by itself
when that thread ends, so a crash cannot leave it held). The display may still turn off;
nothing asks for away mode. It does not stop a sleep somebody chooses -- the Start menu, a
lid, the power button -- or an update's restart. The log says it once at start:
`I1886 KEEP AWAKE: this board asks Windows not to sleep while the detector runs (the display
may still turn off); OD_KEEP_AWAKE=off leaves it to the power plan`, or
`I1886 KEEP AWAKE: Windows refused the request ...` if the call answers 0.

**The detector holds it, not the launcher.** The detector is the process that must be awake
to score; it is alive for the whole session however it was started (the launcher, a shortcut
straight at `opendartboard.exe`, a console); and its log is the one #1787 posts, so the line
can be read back from a board day. The launcher prints nothing while a board works, keeps no
log, is busy for seconds between two detectors, and would otherwise keep a PC awake on a dead
board's "press Enter".

**The pin.** `OD_KEEP_AWAKE=off`, exactly, for a club that wants its own power plan to
decide: no request is made and the log says
`OD_KEEP_AWAKE=off is set: this board does not ask Windows to stay awake, so the power plan
may sleep it mid-session and its Station goes silent (#1886)`. Anything else -- `OFF`, `on`,
empty -- keeps the request, `OD_SCHEDULED_RESTART`'s rule: a typo keeps the board awake.

**A Pi: nothing, and why.** The package (`distributions/debian_arm64`,
`templates/opendartboard.service.template`) installs on Raspberry Pi OS Lite: no desktop, so
no idle power manager, and logind's `IdleAction` ships as `ignore`. Nothing on a packaged Pi
suspends it on its own, so there is nothing to inhibit and the unit takes no inhibitor lock;
on Linux the Request compiles to nothing and says nothing.

**Tested** by `1886-keep-awake` (`testers/i1886_check.sh`, 17 s): the decision and the pin
pure; the Windows branch compiled with `_WIN32` against `testers/fixtures1886/windows.h`, a
stand-in that records each call -- one request with `0x80000001`, one release with
`ES_CONTINUOUS`, no call under the pin, a refusal said as refused, the line said once;
`main.cpp` read for one Request between the one-board claim and the Scorer; and two mutation
proofs inside the harness (the flags made `ES_DISPLAY_REQUIRED`: 2 red; the pin compared with
`"of"`: 5 red). The real call is MSVC's and kernel32's, built by release.yml, and runs only
on a board.

## Why a camera offers no line, counted (turnaus#1911), and `OD_STRAIGHT_PX`, opt-in

**The census.** Every published dart now logs one line naming each camera's reason and the
figures the gates judged (`shaft_axis::refusalCensusLine`, written by `geometry_detector.cpp`):

    I1911 REFUSALS window=17 path=vote score=D16 r=0.9615 gate=2.50
      cam1=not-straight,rms=3.03,elong=9.10,scale=1.00 cam2=rim-only,... cam3=ok,...

`rms` is the kept centreline's scatter (the 2.5 px straightness gate's figure), `elong`
extent over median width (the 3.0 elongation gate's), `scale` the sigma factor an admitted
line carries, `r` the published board radius (1.0 the double's outer wire). The reasons are
the refusal's own first words: `not-straight`, `not-a-shaft`, `rim-only` (#1689),
`no-figure`, `no-frame`, `direction-unusable`, `other` (departure, clean, support floor). An END
writes none; the binary the bakeoff below measured (the source of 5e939a2) wrote one for each END, every
camera `other`, and the census leaves such a line out.

`testers/i1911_census.py --log <log> [--log ...] [--label <name>] [--each]` counts them by
camera, by radius bin and by reason, over a bakeoff replay's `<run>.txt` or a board's log.
A log without the line (every board before this) is read from the stories every board
since #1555 writes: the `PATH:` line per dart, the `LINES:` line after it, and the radius
from the `board_radius` of the `TURNAUS:` push that posted the dart (i1789's join, by
sector). From the stories an axis the solver itself excluded reads `solver`. Radius bins:
under the treble (`<0.58`), the treble (99-107 mm), `0.63-0.90`, `0.90-0.95` (the issue's
split, the run-in to the double), the double (162-170 mm), past it, and `unknown` where no
radius was published (a vote's MISS, most of the rim-only ones). Refusals are counted per
camera per dart, so one dart can carry three.

**The three Pi sessions** (device/2, Pelipaikka 6; logs fetched from Turnaus,
`sessions/<day>/device-2.log`, 2026-10-18's session served under 2026-10-19):

| session | darts | vote | r > 0.90 | vote at r > 0.90 |
|---|---|---|---|---|
| 2026-10-15 (0.1.15) | 3090 | 818 (26.5%) | 185 | 153 (83%) |
| 2026-10-18 (0.1.15) | 470 | 118 (25.1%) | 32 | 22 (69%) |
| 2026-10-20 (0.1.18) | 92 | 40 (43.5%) | 9 | 6 (67%) |

By reason and camera (refusals; in brackets, those on vote darts):

| reason | 10-15 cam 1 / 2 / 3 | all | 10-18 cam 1 / 2 / 3 | all | 10-20 cam 1 / 2 / 3 | all |
|---|---|---|---|---|---|---|
| not-straight | 413 / 1348 / 413 | 2174 (1004) | 81 / 148 / 71 | 300 (191) | 27 / 35 / 23 | 85 (64) |
| rim-only | 242 / 339 / 331 | 912 (841) | 31 / 22 / 41 | 94 (83) | 9 / 15 / 8 | 32 (29) |
| not-a-shaft | 20 / 338 / 22 | 380 (145) | 4 / 13 / 1 | 18 (10) | 1 / 3 / 1 | 5 (4) |
| no-figure | 7 / 3 / 12 | 22 (21) | - | - | - | - |
| other | 7 / 5 / 6 | 18 (17) | 1 / 2 / 2 | 5 (5) | 1 / 2 / 1 | 4 (4) |
| solver | 0 / 1 / 0 | 1 (0) | 0 / 0 / 1 | 1 (0) | - | - |

By reason and radius bin (`<0.58` / treble / `0.63-0.90` / `0.90-0.95` / double / `>1.00` / unknown):

| reason | 2026-10-15 | 2026-10-18 | 2026-10-20 |
|---|---|---|---|
| not-straight | 751 / 347 / 825 / 48 / 69 / 0 / 134 | 113 / 27 / 116 / 11 / 10 / 0 / 23 | 29 / 8 / 23 / 3 / 4 / 0 / 18 |
| rim-only | 26 / 21 / 142 / 74 / 173 / 0 / 476 | 5 / 0 / 7 / 12 / 22 / 0 / 48 | 0 / 0 / 2 / 4 / 5 / 0 / 21 |
| not-a-shaft | 150 / 73 / 128 / 2 / 6 / 0 / 21 | 7 / 1 / 6 / 2 / 0 / 0 / 2 | 2 / 0 / 2 / 0 / 0 / 0 / 1 |

The not-straight residuals, and what a wider gate reaches:

| session | not-straight | median px | at or under 3.0 | at or under 4.0 | vote darts a 3.0 / 4.0 gate gives two lines |
|---|---|---|---|---|---|
| 2026-10-15 | 2174 | 5.46 | 309 | 726 | 83 / 192 of 818 |
| 2026-10-18 | 300 | 5.10 | 63 | 108 | 14 / 27 of 118 |
| 2026-10-20 | 85 | 6.68 | 8 | 23 | 4 / 9 of 40 |

The last column is an upper bound: a dart short of two lines whose not-straight refusals at
or under the gate would bring it to two, before the solve says anything about them.

**What the live board says.** Near the double the vote is fed by `rim-only`, not by
straightness: at r > 0.90 the 2026-10-15 session holds 247 rim-only refusals against 117
not-straight, and most rim-only refusals are on darts that published no radius at all.
Inside 0.90 `not-straight` dominates, and camera 2 carries three times the others' share on
2026-10-15 (1348 of 2174; the same camera holds 338 of the 380 `not-a-shaft`). Two thirds of
the not-straight residuals are over 4 px, so a gate at 3.0 or 4.0 reaches a minority of
them: 10% / 23% of the vote darts on 2026-10-15 at best.

**The fixtures** (the six bakeoff replays below, at the default gate; the `OD_SCORE_PATH=vote`
pin left out, every one of its darts being a vote):

| | darts | vote | r > 0.90 | vote at r > 0.90 |
|---|---|---|---|---|
| six replays | 151 | 37 (24.5%) | 17 | 15 (88%) |

| reason | cam 1 / 2 / 3 | all (on vote darts) | `<0.58` / treble / `0.63-0.90` / `0.90-0.95` / double / `>1.00` / unknown |
|---|---|---|---|
| not-straight | 19 / 34 / 15 | 68 (46) | 25 / 10 / 17 / 10 / 6 / 0 / 0 |
| rim-only | 13 / 16 / 16 | 45 (35) | 1 / 0 / 12 / 11 / 8 / 0 / 13 |
| not-a-shaft | 0 / 2 / 2 | 4 (0) | 2 / 0 / 2 / 0 / 0 / 0 / 0 |
| no-figure | 0 / 1 / 0 | 1 (1) | 0 / 0 / 0 / 0 / 0 / 0 / 1 |

The fixtures' not-straight residuals sit lower than the live board's: median 3.88 px against
5.10-6.68, 17 of 68 at or under 3.0 and 36 at or under 4.0, and 8 / 15 of the 37 vote darts a
3.0 / 4.0 gate would give two lines. The gate was set where the fixtures' refusals are, and the
live board's are further out.

**The experiment.** `OD_STRAIGHT_PX=<px>` (`shaft_axis::straightGatePx`) moves the
straightness gate; unset, empty, unparsable or not above zero is 2.5. A line admitted above
2.5 px carries its perpendicular sigma multiplied by rms / 2.5 (`straightSigmaScale`, applied
in `entry_intersection::detail::weighAt` and the seed solve): a 5 px line is a constraint
with twice the sigma, a quarter of the weight. At or under 2.5 the factor is exactly 1.0, so
the default cannot move. A widened line is still one constraint: the factor is a weight and
nothing counts it, so TOO-FEW-CONSTRAINTS still guards #1505's phantom and #1535's re-report.
The rescue's corridor (`OD_AXIS_RESCUE`, #1586) is drawn at the same gate, so the two
switches together move both.

**How this differs from #1586's rescue.** The rescue cuts a refused figure down to its
dominant straight component and fits that, every gate unchanged, as a last resort held back
wherever two plain lines solve. This admits the whole figure's own line as it was fitted,
weaker in proportion to its scatter, and it joins any solve, including one that already had
two lines: a third, looser line now re-weighs a solve the rescue would have left alone,
which is the S15 -> T15 shape #1586 met.

**Bakeoff** (capture clock, `OD_WINDOW_UNIT=cycles OD_SPIKE_THRESHOLD=0.006 OD_LONE_CAMERA=on
testers/i1555_run.sh`, 2026-10-20, one binary, the gate unset then 3.0 then 4.0; 1,259 / 1,131 /
1,280 s at load 6-14 with other checkouts' work alongside). The census beside each row is the six
replays' (the pin left out):

| | 2.5 (unset) | `OD_STRAIGHT_PX=3.0` | `OD_STRAIGHT_PX=4.0` |
|---|---|---|---|
| rig-20260918 (2 windows) | 38/40, phantoms 2 (0 scoring) | 38/40, phantoms 2 (0 scoring) | 38/40, phantoms 2 (0 scoring) |
| rig-20260922 (2 windows) | 44/46, 0 phantoms | **42/46**, 0 phantoms | **42/46**, 0 phantoms |
| rig-20260929 (2 windows) | 61..67/72 | **60..66/72** | **58..64/72** |
| pooled | 143..149/158 | **140..146/158** | **138..144/158** |
| r18+r22 | 82/86 | **80/86** | **80/86** |
| census: vote darts of 151 | 37 | 31 | 26 |
| census: not-straight refusals (on vote darts) | 68 (46) | 51 (35) | 32 (22) |
| census: not-straight at r > 0.90 | 16 | 12 | 8 |

**Every newly solved dart that changes the published score turns it wrong.** At 3.0 six vote
darts solve. Three publish the vote's own score (rig-20260918 window 26's S20 in both windows,
rig-20260922's S7 in windows 9 / 11). Two are **rig-20260922's S7 in windows 15 / 17, exact on
the vote at 0.90 and now S19 at 0.70 across the 7/19 wire, in both windows**: the dart #1586's
rescue turned the same way (opening v5.3). The sixth is rig-20260929 opening's window 35, a vote
T19 now S19, judged wrong by the ordinal join. At 4.0, the same six, plus rig-20260918 window 25's
S5 in both windows (the same score) and rig-20260929's window 6 in both windows, a vote T14 now
S14, judged wrong. Two vote darts (rig-20260918 window 23, rig-20260929 window 27) move from
TOO-FEW-CONSTRAINTS to NEAR-PARALLEL and still publish the vote. No phantom is added, no visit
publishes more than was thrown, and no dart the geometry already solved changes score
(confidence moves on a few between 0.90 and 0.70). On the fixtures, then, the wider gate gains no
dart: where its line agrees with the vote nothing changes, and where it disagrees the vote was
right. **The default stays 2.5.** That is the maintainer's call, made from these rows.

**Why the fixtures disagree with the live board's appetite.** The live board's 2.5-3.0 band
holds 309 / 63 / 8 refusals over the three sessions, and those darts are not judged here: the
live logs carry the corrections (Turnaus's truth line) but no annotation of the lines. A live
A/B is the measurement this cannot replace.

**Tested** by `1911-straight` (`testers/i1911_check.sh`): the arithmetic, the doubled sigma
through a planted solve, a displaced widened line pulling the entry less, a widened line
alone refused as TOO-FEW-CONSTRAINTS, the switch's parse and the census words, then five
mutations of scratch copies each predicted to turn named assertions red, and the census
reader's self-test.

## The sisal census (turnaus#1909): the solve's error, radial and tangential, and `OD_SISAL_MM`, opt-in

**The question.** A dart's tip rests 1..3 mm into the sisal below the wires' plane, and a
line transported to that plane meets it short of or past the scoring point by the depth
times the cotangent of the dart's angle to the board. Before building a term for it, the
census asks whether the solved entry's error is radial at all.

`testers/i1909_census.py --run <bakeoff dir> [--label <name>] [--rows] [--sisal 1 2 3]`
reads the four annotated replays a `testers/i1555_run.sh` bakeoff leaves (r18 dev/open,
r22 dev/open), binds every matched, solved dart to its annotated throw with i1647's
`collect` (i1511's matcher, imported), and splits *solved minus reference* at the reference
into radial (+ = the solve lies further out) and tangential, in i1911's radius bins (on the
reference's radius). Two references: `tip`, the annotated board-contact pixel of every
camera carried to canonical mm through that camera's own logged model (`I1647FIT`) and
averaged, which is where the dart visibly meets the board and carries each camera's
parallax; and `annX`, the crossing of the annotated shaft lines, which is the fit's error
alone and has the same blind spot for depth the solve has. `VECTOR` is the mean error in
fixed board directions (`up` the 20, `right` toward the 1): a depth term slides every dart
along its own lean, and darts from one oche lean alike, so it would show as a mean vector,
not as a radial bias.

**Measured** over #1911's unset bakeoff (`runs-wt-1911/bake-unset`, `OD_WINDOW_UNIT=cycles
OD_SPIKE_THRESHOLD=0.006 OD_LONE_CAMERA=on`; unset `OD_STRAIGHT_PX`, the solve this branch
leaves byte-identical), 63 solved matched darts. Medians of the absolute parts, then the
signed means, mm; `share` is sum rad² over sum |e|²:

| ref | bin | n | rad med | tan med | rad mean | tan mean | rad rms | tan rms | share |
|---|---|---|---|---|---|---|---|---|---|
| tip | `<0.58` | 32 | 1.10 | 1.85 | +1.15 | +0.68 | 2.03 | 3.00 | 0.31 |
| tip | treble | 14 | 2.73 | 1.69 | +1.28 | +1.91 | 3.52 | 2.23 | 0.71 |
| tip | `0.63-0.90` | 16 | 3.90 | 3.08 | +2.01 | +1.51 | 5.29 | 5.46 | 0.48 |
| tip | `0.90-0.95` | 1 | 2.09 | 3.02 | +2.09 | -3.02 | 2.09 | 3.02 | 0.32 |
| tip | all | 63 | 1.69 | 1.95 | +1.41 | +1.11 | 3.47 | 3.66 | 0.47 |
| annX | `<0.58` | 31 | 1.02 | 0.61 | +0.32 | +0.28 | 1.45 | 1.64 | 0.44 |
| annX | treble | 14 | 1.34 | 1.34 | +0.28 | +1.33 | 1.72 | 1.61 | 0.53 |
| annX | `0.63-0.90` | 17 | 0.82 | 0.95 | +0.46 | -3.33 | 1.47 | 10.44 | 0.02 |
| annX | all | 63 | 1.13 | 0.77 | +0.36 | -0.50 | 1.51 | 5.60 | 0.07 |

(annX's `0.63-0.90` tangential rms is r18 v2.3's annotated lines, which cross 30 mm off in
both windows; the medians are the figure to read.) No double-bin dart solved and matched.
The mean vector against `tip` is (up +0.65, right -0.41) mm, |0.76| mm, against a scatter of
4.98 mm rms; against `annX` |1.07| mm against 5.70.

**The radial part does not dominate.** Over all 63 it is 47% of the squared error against
the tip and 7% against the annotated crossing; only the treble bin leans radial (71%
against the tip, median 2.73 mm radial to 1.69 tangential), and its radial mean is +1.28 mm
OUTWARD, which no depth term produces (a slide follows the dart's lean, not the radius).

**And the term would be small on these fixtures whatever the census said.** The
transported lines lie in the board plane and all pass through the entry, so they fix the
entry and say nothing about the dart's angle to the board -- the issue's premise that "the
axis's angle to the plane is what the transported lines give" does not hold. The angle needs
each camera's centre. `--sisal` recovers it from the camera's own homography (a pinhole with
square pixels and the principal point at the frame's centre leaves the focal length the one
unknown, and `r1 . r2 = 0`, `|r1| = |r2|` answer it), takes the dart's 3D axis as the line
common to every used camera's plane through its centre and its fitted line, and slides the
solved entry along it by d / sin(elevation). On the same 63 darts: focal 757-854 px (median
789) on every camera of both rigs, and the darts stand at **median 81.3 degrees to the
board** (p10 73.9, p90 85.9; the shallowest 56.7). So the slide is d x cot(81 deg), about a
sixth of the depth:

| d (mm) | shift med / max (mm) | tip rad med / tan med (all) | tip treble rad med | annX rad med | ring calls moved (spec radii) |
|---|---|---|---|---|---|
| unset | 0 / 0 | 1.69 / 1.95 | 2.73 | 1.13 | - |
| 1 | 0.15 / 0.66 | 1.79 / 1.96 | 2.77 | 1.07 | 2 |
| 2 | 0.30 / 1.31 | 1.89 / 1.94 | 2.82 | 1.04 | 2 |
| 3 | 0.46 / 1.97 | 1.98 / 1.94 | 2.86 | 1.21 | 2 |

The radial error against the tip grows with d, the tangential holds, and the only ring call
any depth moves is r22 v8.1's T1 (solved 99.03 mm, 0.03 mm outside the treble's inner wire),
in both windows, from the right answer to the wrong one. The two surviving fixture errors are
untouched: r18 v5.1 (thrown S15, solved T15 at 96.3 mm, standing at 84-85 degrees) would
need about 3 mm inward and moves 0.1-0.3 mm.

**`OD_SISAL_MM=<d>` is built anyway, opt-in, so the rows could be measured rather than
modelled** (`sisal_slide.hpp`, applied in `solveEntry` before anything reads the entry, so the
tips, the score, the wire question and the census lines all see the slid point). Unset
(`Params::sisalMm` 0) nothing in it runs and every solve is byte-identical. It refuses by
name -- fewer than two cameras placing an axis plane, no frame size, no focal length, an axis
under 30 degrees to the board -- and the BOARD line gains `| sisal=<mm>mm (<story>)` only
where it is set; under `OD_GEO_SCORE=on` an `I1909SISAL` line carries the shift and elevation.
`i1555_run.sh` forwards it.

**The bakeoff, replayed** (`OD_WINDOW_UNIT=cycles OD_SPIKE_THRESHOLD=0.006 OD_LONE_CAMERA=on
OD_SISAL_MM=<d> testers/i1555_run.sh`, all seven replays, one binary built from 304f74d;
`unset` is #1911's run of the same solve, `runs-wt-1911/bake-unset`):

| OD_SISAL_MM | pooled | r18+r22 | r29 | shift med / max (mm) | tip rad / tan med (all) | darts that changed their call |
|---|---|---|---|---|---|---|
| unset | 143..149/158 | 82/86 | 61..67/72 | 0 / 0 | 1.69 / 1.95 | - |
| 1 | 142..148/158 | 82/86 | 60..66/72 | 0.18 / 0.66 | 1.79 / 1.95 | r29-dev v6.1 S20 -> S1 (wedge) |
| 2 | 141..147/158 | 82/86 | 59..65/72 | 0.35 / 1.31 | 1.89 / 1.94 | r29 v6.1 S20 -> S1 (wedge), both windows |
| 3 | 140..146/158 | 82/86 | 58..64/72 | 0.53 / 1.97 | 1.98 / 1.95 | r29 v6.1 S20 -> S1, both windows; r29-dev v5.3 S3 -> S19 |

(Shift over the solved darts of the six measured replays; the 37 `applied=0` lines at each
d are darts the solve refused before any entry existed, which carry no story.)

The replayed census reproduces the offline model to a hundredth of a millimetre on the
annotated darts (tip radial median 1.89 replayed against 1.89 modelled at d = 2, 1.98 against
1.98 at d = 3), so the model's rows above are the instrument's. No depth fixes a dart: the
annotated fixtures hold at 82/86 at every d, its four misses (three wrong
scores, r18 v5.1's T15 over S15 among them, and one undetected dart) stay what they were, and on rig-20260929 -- the fixture no constant
was fitted to -- every call the slide moves it moves from right to wrong, in the WEDGE, the
direction the census says carries as much error as the ring. A slide that only adds
tangential error to the darts it moves is what a census with no depth signal in it predicts.

**Tested** by `1909-sisal` (`testers/i1909_check.sh`): on the host, the census model's
self-test (the acceptance's plant -- a known axis at 45 degrees and d = 2 moves the entry 2.0
mm radially, the way the dart travels -- and the same dart end to end through two planted
pinholes, centres and focal recovered from H alone to 1e-6) with two mutations (the slide's
sign flipped: 3 named checks red; the axis oriented out of the board: 2); then in a container
`testers/i1909_sisal_check.cpp`, the detector's term through `solveEntry` on three planted
pinhole boards fitted and anchored as the pipeline does it (focal 800 recovered to 0.001 px,
heights to 0.3 mm, the 45-degree dart slid 2.000 mm radially and 0.000 across), with four
mutations of scratch copies (sign flipped: `slide:` and `solve:` red; axis flipped: `solve:`;
the slide computed and not applied: `solve:`; the default moved to 2.0: `plant:`, `off:` and
`solve:`). A rig that throws at a shallower angle, or a board whose wires stand proud of a
worn sisal, is where the census is worth re-running; the default is the maintainer's call
from these rows.

## `OD_UNDISTORT` (turnaus#1905): #1560's kappa on the dart axis, opt-in -- the residual does not move

**What it does.** `OD_UNDISTORT=on` takes the kept centreline's column points through
`lens_census::undistortPx` with `MEASURED_KAPPA` (-2.45e-7 px^-2) before the straightness gate
and the line fit (`shaft_axis::observeShaftAxisOnce`); the gate, the sigma and the line are the
undistorted fit's. The line is taken back to the pixels calibration lives in (the wire fit and
the bull are untouched) as the chord through the re-distorted ends of the kept extent. A number
instead of `on` is that kappa (an experiment's knob); unset, empty, `off` or unparsable is off,
and off is the old fit byte for byte. **The distortion centre is the frame centre**, (640, 360)
on these 1280x720 cameras: no camera here has a measured principal point, and this is
turnaus#1909's assumption (focal lengths 757-854 px recovered from the homographies, the
principal point taken at the centre). With the pin on, each camera's slot on the
`I1911 REFUSALS` line adds `,raw=<px>`, the distorted fit's residual, beside `rms` (then the
undistorted one the gate read), and `testers/i1911_census.py` prints `I1905 RESIDUAL` lines from
the pair: by camera, by radius bin, and how many lines crossed the gate each way.

**Bakeoff** (capture clock, `OD_WINDOW_UNIT=cycles OD_SPIKE_THRESHOLD=0.006 OD_LONE_CAMERA=on
testers/i1555_run.sh`, 2026-10-21, one binary, unset then `OD_UNDISTORT=on`; 766 / 722 s at load
about 2). Unset is the baseline exactly, and its I1911 / SCORE / PATH / I1512 lines are
#1911's unset run's line for line (bar the takeout `END` lines #1911 itself later dropped):

| | unset | `OD_UNDISTORT=on` |
|---|---|---|
| rig-20260918 (2 windows) | 38/40, phantoms 2 (0 scoring) | **40/40**, phantoms 2 (0 scoring) |
| rig-20260922 (2 windows) | 44/46, 0 phantoms | 44/46, 0 phantoms |
| rig-20260929 (2 windows) | 61..67/72 | 61..67/72 |
| pooled | 143..149/158 | **145..151/158** |
| r18+r22 | 82/86 | **84/86** |
| census: vote darts of 151 | 37 | 37 |
| census: not-straight refusals (on vote darts) | 68 (46) | 73 (46) |
| census: not-straight median | 3.88 px | 3.67 px (five more, all marginal) |

**The residual, raw against undistorted, over every camera with a centreline (407 lines):**

| | n | raw median | undistorted median | median raw - undistorted | best | worst |
|---|---|---|---|---|---|---|
| all | 407 | 1.09 | 1.14 | -0.02 px | +0.05 | -0.91 |
| cam 1 / 2 / 3 | 138 / 134 / 135 | 1.06 / 1.54 / 0.90 | 1.09 / 1.58 / 0.93 | -0.02 / -0.03 / -0.02 | | |
| r < 0.58 | 212 | 1.16 | 1.18 | -0.02 | +0.04 | -0.27 |
| 0.90-0.95 | 22 | 2.02 | 2.03 | -0.09 | +0.01 | -0.19 |
| double | 10 | 4.53 | 4.69 | -0.16 | +0.02 | -0.42 |
| the not-straight ones | 73 | 3.63 | 3.67 | -0.07 | +0.04 | -0.91 |

**The measured kappa does not straighten a single dart.** No line anywhere improves by more
than 0.05 px, no refused line crosses under the gate, and near the frame edge, where the issue
expected the bow, the darts get slightly LESS straight (double ring median -0.16 px). The
largest single move, -0.91 px, is rig-20260929 window 35 camera 1, a 40 px composite. So
kappa is not what puts the fixtures' not-straight residuals at 3.9 px, and it cannot be what
puts the live board's at 5-7 px: it bends a 230 px rod at this frame's edge by under a pixel
(the pure check prints 0.32 -> 0.21 px rms for one), against refusals measured in pixels.

**Why the bakeoff moves anyway, and why that is not the pin working.** Five lines cross the
gate the other way, 2.31-2.45 px raw to 2.53-2.65 px undistorted. One of them is the whole
gain: rig-20260918 window 17 camera 3 (2.43 -> 2.65) drops out, cameras 1 and 2 alone solve
S15 where the three solved T15 across the treble wire (WIRE-UNCERTAIN either way), and S15 is
the throw, in both windows. The other four (rig-20260922 windows 3, 23 / 25, camera 2) change
no published score. That is a marginal, wrong-leaning line refused by accident, the opposite
of the mechanism the issue built: a gate lowered under 2.43 px would refuse the same line
(what else it would refuse is not measured here).

**The default stays off** until the maintainer decides otherwise from these rows. The rows
argue for off: the +2 is one dart in two windows, reached by refusing a line, not by admitting
a curved one, and the transform's own premise (a curved silhouette that undistortion makes
straight) is falsified on all 407 lines. What would be worth measuring next: the same census
at `OD_UNDISTORT=+2.45e-7` (sign flipped). If the residual falls there, the darts' curvature
is lens-like and the census's sign or centre is wrong for these cameras; if it does not, the
residual is not lens at all (a shadow lobe, a flight, the morphology), which is #1911's
conclusion reached from the other side.

**Tested** by `1905-undistort` (`testers/i1905_check.sh`): a 230 px rod drawn through kappa
-1.1e-6 (lens_census.hpp's worst corner) at the edge of a 640x480 frame bows 4.1 px and
scatters 1.26 px raw, so a 1.0 px gate refuses it; straightened it scatters 0.33 px and is an
axis; its line is the chord of the distorted true ends (0.000 deg, 0.03 px); off and a kappa
with no centre answer the default observation field for field; the parse and the census slot.
Then three mutations of a scratch copy of `shaft_axis.hpp`, each predicted to turn named
assertions red: kappa's sign flipped (5: `straight:` 2, `transport:` 2, `census:` 1), the line
never transported back (2: `transport:`), and the default moved to `on` (1: `parse:`). The
plant's gate is 1.0 px and not 2.5 because a stronger kappa thins the drawn rod under two pixels
before it bends it past 2.5 (measured at -1.8e-6..-3e-6: 59-70 px rms of fragments either way).

## `OD_SHAFT_ONLY` (turnaus#1907): the silhouette cut at the flight, the shaft fitted, opt-in

**What it does.** A dart's figure is a thin shaft and a wide flight, and the whole figure's
centreline bends where the flight begins, so the 2.5 px straightness gate refuses a dart one
line explains everywhere but in its flight. With `OD_SHAFT_ONLY=on` the figure is binned along
the whole fit's line, the tip end is found (the pipeline's own tip, projected onto the line;
the narrower end where no tip was found), and walking from it the figure is cut at the first
column where the width reaches 2.0x the shaft's median (the tip-side quarter of the columns)
and stays there for 4 columns. The tip-side piece is kept and fitted again with every gate
unchanged. No step, or a kept piece under 12 columns, and the answer is the whole figure's.
`OD_SHAFT_ONLY=refused` cuts only a figure the whole fit refused. Unset is today's fit byte
for byte. The tip's own extraction (`detectTipAndCenter`) reads nothing new: the hint goes
from the tip to the axis, never back. With the pin on, every camera on the `I1911 REFUSALS`
line adds `,cut=<px|->,ratio=<x|->,whole=<px>` (the cut's distance from the tip end, the
cut-off piece's median width over the shaft's, and the whole figure's residual), and
`testers/i1911_census.py` prints `I1907 SHAFT` lines from them.

**The bakeoff** (`OD_WINDOW_UNIT=cycles OD_SPIKE_THRESHOLD=0.006 OD_LONE_CAMERA=on
testers/i1555_run.sh`, one binary, seven replays, runs-wt-1907). Off is the baseline: its
`I1911`, `SCORE`, `PATH`, `I1512` and `I1511AXIS` lines are #1905's off run's line for line
(1,767 lines over the seven replays, with the `Processing: <ms>` wall time stripped).

| | off | on |
|---|---|---|
| pooled | 143..149/158 | **147..153/158** |
| r18+r22 | 82/86 | **83/86** |
| rig-20260918 | 38/40 | 38/40 |
| rig-20260922 | 44/46 | **45/46** |
| rig-20260929 | 61..67/72 | **64..70/72** |
| r18 pin (vote) | 17/20 | 17/20 |

Six published calls change, and the off run's and the on run's darts are counted separately:
**five wrong to right** (rig-20260922 dev v7.2 S19 -> S3; rig-20260929 v3.1 S6 -> S13 and
v10.3 S3 -> S17, each in both windows), **one right to wrong** (rig-20260929 opening v9.3,
T19 -> S19, a ring call). No undetected, phantom or off-board count moves. The v7.2 fix is the
issue's case exactly: cams 1 and 2 were refused not straight at 5.05 and 5.30 px whole, and were
cut at 125 and 112 px from the tip at width ratio 5.9 and 6.3, where they scatter 0.59 and 1.24 px.
The v9.3 loss is the case to watch: cams 2 and 3 were cut at 40 and 48 px at ratio 2.16 and
2.13, just over the step. That is most likely the barrel's step, not the flight's. Elongation
fell from 11.1/12.3 to 5.5/5.8, and the shorter line solved to r 0.6457 against the triple's
outer wire at 0.629.

**The census** (the six bakeoff replays, the pin left out; `I1911`/`I1907` lines):

| | off | on |
|---|---|---|
| darts / vote | 151 / 37 | 151 / **22** |
| not-straight (cam 1/2/3) | 19/34/15 = 68, 46 on vote darts | 5/11/4 = **20**, 7 on vote darts |
| not-straight median residual | 3.88 px | 3.43 px |
| not-a-shaft | 4 | 5 |
| rim-only | 45 | 45 |

Of 407 cameras with a figure, 336 were cut. The median cut is 138 px from the tip (cam 3: 80
px) at a width ratio of 3.66. The median residual goes from 1.09 px whole to 0.55 px after (cut
cameras: 1.19 to 0.53). 68 whole figures were over the gate and 20 answers are. 48 cut figures
crossed under the gate, **none crossed over**, and the cut answers read 318 ok, 13 not straight
and 5 not a shaft. On vote darts: 24 cut, residual 2.89 to 0.98 px, 10 admitted. 142 of the
336 cuts have a ratio under 3.0, 61 of those leave an elongation under 6, and 93 cuts are under
60 px. That is the barrel population the v9.3 loss belongs to. A higher `shaft_step_ratio`
(3.0) is the next knob to measure. It is a field of `AxisParams` and is not read from the
environment.

**The default stays off** until the maintainer decides otherwise from these rows. This is the
first pin in the #1911/#1909/#1905 stack that admits straighter lines and solves more darts
right: +4 pooled, net of one ring call lost.

**Tested** by `1907-shaft-only` (`testers/i1907_check.sh`). The plant is a synthetic shaft
(5 px wide) whose flight (24 px wide, sitting 9 px off the shaft's line and drifting 0.3 px/px)
begins 120 px from the tip. The whole figure scatters 5.23 px and is refused not straight. With
the hint, without it (the narrower end) and drawn reversed, it is cut at 120.0 px (truth 120,
gate 2 px) at ratio 4.53, and the kept shaft scatters 0.22-0.27 px on the shaft's own line
(0.00-0.01 deg). A plain rod is never cut and answers the off fit field for field. `refused`
leaves an admitted figure whole. The default and the census slot are checked too. Then two
mutations of a scratch copy of `shaft_axis.hpp`, each predicted to turn named assertions red.
The cut taken from the wrong end (the issue's mutation, 15: `cut:` 3, `straight:` 3, `angle:`
3, `ratio:` 3, `mode:` 2, `census:` 1): the flight's width is read as the shaft's, no step is
ever found, and the bent whole is the answer. The default moved to `on` (2: `parse:` 1, `off:` 1).

## `OD_VOTE_WEIGHT` (turnaus#1908): the string vote weighed by each camera's evidence, opt-in

**What it does.** On the degraded path the string vote counts cameras. With
`OD_VOTE_WEIGHT=fit` every reading that votes (it may vote and its wedge is not asserted) is
weighed, and the score string with the largest total is the weighted winner. The weight is the
product of three factors. The axis factor is 1.00 for an admitted line, gate/rms held to
[0.25, 0.90] for not straight, 0.25 for rim only and 0.50 for any other refusal. The ring factor
is 0.50 where a ring was zeroed (#1517). The sectors factor is the calibration's twenty-fold R,
held to [0.50, 1.00]. The weighted winner publishes only where all four hold: it is a different
string from the majority's, it beats the majority's total by 0.10, its own total is at least
0.50, and one camera in its group saw the dart in the scoring area. Otherwise the majority's
choice publishes field for field. No reading is ever added. A MISS still does not vote (#1505),
an asserted 20 is not weighed (#1346) and a re-report has already abstained (#1535). With the pin
on, the "Consensus score" and "No consensus" sentences end with
`-- weighted (turnaus#1908): D12=1.00[cam3 1.00] S12=0.50[cam1 0.25,cam2 0.25]; kept (same)`,
and every called dart prints an `I1908VOTE` line. Unset is today's vote byte for byte.

**The bakeoff** (`OD_WINDOW_UNIT=cycles OD_SPIKE_THRESHOLD=0.006 OD_LONE_CAMERA=on
testers/i1555_run.sh`, one binary, seven replays, runs-wt-1908). Off is the baseline: its
`I1911`, `SCORE`, `PATH`, `I1512` and `I1511AXIS` lines are #1907's off run's, line for line
(1,767 lines, with `Processing: <ms>` stripped).

| | off | fit | shaft (#1907) | fit + shaft |
|---|---|---|---|---|
| pooled | 143..149/158 | 139..145/158 | 147..153/158 | 145..151/158 |
| r18+r22 | 82/86 | 80/86 | 83/86 | 81/86 |
| rig-20260918 | 38/40 | 38/40 | 38/40 | 38/40 |
| rig-20260922 | 44/46 | 42/46 | 45/46 | 43/46 |
| rig-20260929 | 61..67/72 | 59..65/72 | 64..70/72 | 64..70/72 |

Fit against off changes four calls, **all right to wrong, none wrong to right**. In
rig-20260922 v3.2, D20 became D1 in both windows. In rig-20260929 v2.3, T11 became S11 in both
windows. Fit + shaft against shaft changes two calls, the same v3.2 pair, both right to wrong.
Every overturn is on a dart where no two cameras agreed (`agreeing=1`). The #1517 fallback took
the first complete camera, and it was right. The weighting moved the call to the one camera with
an admitted line (1.00), and that camera's tip was wrong. On v3.2 cam 3's D1 sat 1.83 mm from a
wedge wire (`I1628LONE near=1`). On v2.3 cam 3 read S11 against cam 1's T11 and cam 2's S8. No
consensus was overturned in any replay. The issue's case, two weak cameras agreeing against one
strong camera, never happens on the fixtures. Under fit, 87 + 24 geometry darts and 40 + 5 vote
darts read `same` or `tie`.

**What the factors measure.** A straight axis is evidence about the line. It is not evidence
about where that camera put the tip. On the degraded path a camera with an admitted line is
usually the only line the solve had, so "TOO-FEW-CONSTRAINTS" is already a statement that its
tip could not be checked. The sectors factor is inert on the live board, where every calibration
printed `sectors R=1.000` (10-15, 10-19 and 10-20).

**The live census** (`testers/i1908_vote_census.py`, the session logs joined to the operator
API's truth line). A shipped log names each camera's axis refusal in its `PATH: DEGRADED`
sentence, so each weight can be recovered. It does not carry each camera's score string, and it
does not say whether a dissenting camera voted or read a MISS: `I1628LONE` is behind the census
pin. So the weighted winner cannot be replayed, and the census counts where an overturn is
structurally possible. 840 vote-path COUNTED darts were joined: 801 on 10-15, 0 on 10-19 (every
row is DROPPED) and 39 of 40 on 10-20. Of those, 819 stood and 21 were corrected. An overturn is
possible on 4 corrected darts and on **129 that stood**. Of the 21 corrections, 9 were a double
published for a single, 6 were a dart off the board published as a hit, and 6 were something
else. No weighting can reach 17 of them. On those the published camera already outweighs every
other voter, or it is the only camera that could vote.

**The default stays off.** On every measurement the pin made it is a loss, and the live bound
puts 129 standing darts within its reach against 4 corrected ones.

**Tested** by `1908-vote-weight` (`testers/i1908_check.sh`). The tree must pass whole. Two
rim-only S12 (0.25 each) do not outvote one admitted D12 (1.00), against a control where the
majority alone publishes S12. The three factors are checked, and same, tie and floor publish the
majority's choice. A winner only rim-only cameras read, a MISS and an asserted 20 are never
weighed into a publish. Then three mutations of a scratch copy of `score_processing.hpp`, each
predicted to turn named assertions red. Weights ignored (the issue's mutation, 10: `issue:` 1,
`account:` 2, `weight:` 3, `keep:` 2, `guard:` 2). The default moved to `fit` (`parse:` 1). The
rim guard removed (`guard:` 1).

## `OD_FOCAL_PX` (turnaus#1906): the focal solvePnP is given -- and nothing that scores reads that pose

**What it does.** `OD_FOCAL_PX=<f>` gives `perspective_processing.cpp`'s solvePnP the focal
length `f` px on every camera; `OD_FOCAL_PX=<f1>,<f2>,<f3>` gives camera i (in `--cams` order)
slot i, and a camera past the list's end keeps the guess. Unset, empty or unparsable (a word,
zero, a negative, an empty slot, over 100000) is no pin on any camera -- a malformed list is
refused whole, said once at WARN, never half-applied. The matrix is square pixels, the
principal point at the frame's centre, no skew (`focal_pin.hpp`). The per-start calibration
line says which f each camera's pose was solved with:
`Camera 2 reprojection: 32.18 px mean, 41.34 px worst, over 20 points, solved at f=455.0 px
(the 120-degree guess)` -- or `(OD_FOCAL_PX)`. `i1555_run.sh` forwards it.

**The unset value is not 424 px.** The guess is `(cols / 2) / tan(60 deg)` scaled by the
imaged doubles radius over 170 mm, so it is a focal that stands every board at the same
369.5 mm (on a 1280-wide frame) and reads 424 px only for a board imaged at 195 px radius. On
the bakeoff it was **406-457 px**: 425-443 on rig-20260918, 453-457 on cameras 1 and 2 of
rig-20260922 / rig-20260929 and 406-411 on their camera 3. The "300 mm standoff" above came
from a different division and is not this constant's either.

**What the pose reaches.** `processPerspective` returns a rectified image that
`geometry_calibration.cpp` assigns to `rectifiedImage` and never reads (orientation takes the
original frame); its rvec / tvec go to the reprojection line and the debug JPEG and nowhere
else. The wire model is a plane fit with no intrinsics (`wire_model.hpp`), and the dart solve
recovers its own focal from the homographies (`sisal_slide.hpp`, 757-854 px). So no figure the
bakeoff scores can move with this pin, and none did.

**The bakeoff** (capture clock, `OD_WINDOW_UNIT=cycles OD_SPIKE_THRESHOLD=0.006
OD_LONE_CAMERA=on testers/i1555_run.sh`, 2026-10-26, one binary, seven replays,
runs-wt-1906/bake-unset then bake-690 with `OD_FOCAL_PX=690`; 1,000 / 971 s, started at load
3.9 / 3.2). Every `SCORE`, `PATH`, `I1911`, `I1512` and `I1511AXIS` line of the seven replays is
the same in both runs, line for line (3,646 lines, `Processing: <ms>` and the END OF FOOTAGE
wall time stripped):

| | unset (guess, 406-457 px) | `OD_FOCAL_PX=690` |
|---|---|---|
| pooled | 143..149/158 | 143..149/158 |
| r18+r22 | 82/86 | 82/86 |
| rig-20260918 / 22 / 29 | 38/40, 44/46, 61..67/72 | 38/40, 44/46, 61..67/72 |
| wire residual (`wire model: ... rms`), every camera-start | identical (0.86-5.07 deg) | identical |
| solved position, tip ref, 63 darts: radial / tangential median | 1.69 / 1.95 mm | 1.69 / 1.95 mm |
| solved position, annX ref: radial / tangential median | 1.13 / 0.77 mm | 1.13 / 0.77 mm |
| PnP reprojection, 39 camera-starts: median mean / median worst | 32.57 / 48.08 px | 32.18 / 44.98 px |

**The reprojection cannot choose f either.** It is about 32 px mean on every camera at both
focal lengths, and the reason is the correspondences rather than the lens: `findAll
RingWireIntersections` uses one ring (the outer doubles) and builds each model point on a 170
mm circle at the wire's IMAGE angle about the imaged bull, not at its board angle on the
eighteen-degree grid. A perspective-foreshortened angle set laid on a true circle is not a
board any pose can image, so the fit carries a structural ~32 px whatever f is; and twenty
points on one circle constrain f and distance only weakly in any case. The planted check
(`1906-focal`) shows what the same instrument does with true correspondences: a board imaged
at f = 690 from 388 mm solves back to 388.000 mm and 0.000 px at 690, and to 252 mm and 11.1 px
at 424.

| first calibration per replay | guess f | unset mean / worst px | 690 mean / worst px |
|---|---|---|---|
| r18-dev cam 1 / 2 / 3 | 430 / 435 / 425 | 32.99/52.90, 32.59/49.12, 33.24/48.40 | 31.99/43.33, 32.03/42.94, 32.61/47.07 |
| r18-open cam 1 / 2 / 3 | 434 / 443 / 426 | 32.15/51.82, 31.27/48.08, 33.07/49.27 | 31.09/41.83, 30.54/38.95, 32.20/46.32 |
| r22-dev cam 1 / 2 / 3 | 455 / 455 / 407 | 32.57/47.44, 32.18/41.34, 33.53/52.43 | 32.13/47.21, 32.20/44.77, 32.39/43.65 |
| r22-open cam 1 / 2 / 3 | 456 / 453 / 408 | 32.46/48.22, 32.36/41.33, 33.23/51.41 | 31.89/45.42, 32.41/45.13, 32.22/42.16 |
| r29-dev cam 1 / 2 / 3 | 456 / 455 / 410 | 32.17/47.23, 32.18/41.28, 33.14/49.35 | 31.69/45.63, 32.22/45.34, 32.43/44.68 |
| r29-open cam 1 / 2 / 3 | 456 / 455 / 411 | 32.13/47.18, 31.97/40.65, 33.07/50.00 | 31.66/45.56, 32.04/45.14, 32.22/44.22 |

690 lowers the worst point on every camera but camera 2 of rig-20260922 / rig-20260929 --
which is the one camera #1560 measured at 690 -- and moves the mean by at most 1 px. Read
against a 32 px structural floor that is not evidence that the cameras differ, nor that 690 is
right or wrong: this fit cannot tell. The default stays the guess; choosing it is the
maintainer's call, and on these rows it changes no score. A question that would answer f is a
PnP over the board's own grid angles (or #1560's ring census per camera), and the tape measures
below.

**Tape measures, Pi board (Pelipaikka 6).** Not yet taken: distance from each camera to the
bull, height above the board face, and angle to the face, beside the Windows rig's figures
above. They settle f and the standoff at once.

**Tested** by `1906-focal` (`testers/i1906_check.sh`): one compile of the tree
(`testers/i1906_focal_check.cpp`: the parse, the default, the guess's formula -- 1280 wide,
doubles 390 px across, 423.8 px -- slot i to camera i and the guess past the list, the matrix,
the planted pose, the line's words) plus four mutations of a scratch copy of `focal_pin.hpp`,
each predicted exactly: a bad slot ending the list instead of refusing it (3 `parse:`), camera
i given the last slot (2 `camera:`), the principal point's axes swapped (1 `matrix:`), the
default moved to 690 (2 `default:`). Compiles only.

## `OD_EXPOSURE` / `OD_GAIN` (turnaus#1904): the cameras' exposure and gain, pinned at open

**What it does.** Unset, nothing in the program touches exposure or gain: every camera runs
its own auto, exactly as before this section existed. Set, every capture *device* is given
them once at open, after the format and the rate (`exposure_pin.hpp`, called from
`capture_opencv.hpp`):

| | `OD_EXPOSURE=<n>` | `OD_EXPOSURE=auto` | `OD_GAIN=<n>` |
|---|---|---|---|
| V4L2 (the Pi, Linux) | `auto_exposure=1` (manual), then `exposure=<n>`, in `exposure_absolute`'s 100 us steps: 100 = 10 ms | `auto_exposure=3` (aperture priority, the UVC auto) | `gain=<n>`, the camera's raw unit |
| MSMF (Windows) | `auto_exposure=0` (manual), then `exposure=<n>`, in log2 seconds: -7 = 7.8 ms, -6 = 15.6 ms | `auto_exposure=1` | `gain=<n>` |

The mode is set before the exposure on both, and on MSMF that order is load-bearing: OpenCV's
`CAP_PROP_AUTO_EXPOSURE` there writes its own value as the exposure too, so a mode set after
the exposure would overwrite it with 0. A value that is not a number (`OD_EXPOSURE=bright`,
`156abc`) is no pin, said once at WARN; the gain does not take `auto`, because OpenCV has no
generic auto-gain switch.

**What a session log says.** With a pin, one line per property per camera, what was asked and
what the camera reports back -- `Camera 1 exposure: asked 100, got 100 (#1904)`, at WARN with
`(the backend refused the set)` where `set()` returned false. And on every start, pinned or
not, one line per camera saying what the pictures are taken at:

    Camera 1 exposure: manual (OD_EXPOSURE), asked 100, got 100; mode reads manual; gain asked 4, got 4 (V4L2)
    Camera 2 exposure: camera's own (OD_EXPOSURE unset), reads 312; mode reads auto (V4L2 3); gain reads 0 (V4L2)

On MSMF the mode is reported as `mode not readable on MSMF`: OpenCV's read-back of
`CAP_PROP_AUTO_EXPOSURE` there compares the exposure *value* with the auto flag's number
(4.5.1 and 4.14.0 alike), so it would say "auto" exactly when the exposure happens to be 1.
A video file is never given either pin; with a pin set over file sources the log says once
`the pin is a no-op` and nothing else, and unset over files it says nothing at all.

**A UVC camera remembers.** On V4L2 the controls belong to the camera, not to the process: a
board started once with `OD_EXPOSURE=100` and then restarted with the pin unset keeps running
at 100, and its start line says `mode reads manual` under `OD_EXPOSURE unset`. That line is
the tell. `OD_EXPOSURE=auto` for one start hands exposure back (as does unplugging it).

**Picking a value at a venue.** The aim is the one every published-accuracy system takes: the
light bright and even, the exposure short, the dart a crisp dark silhouette on a board whose
light segments are well lit but not white-clipped.

1. Lights on, as they will be for play. Start once unset and read each camera's start line;
   with the camera in auto its `reads` value is where it settled -- a starting point, though
   some UVC firmware reports the last manual value there instead of the live one.
2. See each camera's range: `v4l2-ctl -d /dev/video0 -L` (`exposure_absolute` min/max/step,
   `gain`, `power_line_frequency`). On Windows the range is the camera's driver dialog.
3. Pick the shortest exposure that keeps the light sisal segments clearly lit with nothing
   clipped, a dart in the board reading black. Shorter is a sharper silhouette and less blur
   on an arriving dart. On V4L2 stay under one frame period (333 at 30 fps): a longer
   exposure cuts the frame rate, which the per-camera rate line would then report.
4. Under mains-driven light (50 Hz here) make it a multiple of 10 ms -- 100, 200, 300 on V4L2
   -- or the picture beats with the flicker and the motion detector sees it. LED rings on a
   steady supply do not care. MSMF's log2 steps cannot land on 10 ms; -7 is the nearer.
5. Gain last and as low as the light allows: it brightens the noise with the picture.
6. Start with the pin and check every camera's start line says `got` what was asked and
   `mode reads manual`. A camera that rounds the value says so there.

`testers/i1904_run.sh` opens captures through `OpenCvCaptureSource` with the pin set;
`OD_PROBE_DEVICES="0 1 2" OD_EXPOSURE=100 OD_GAIN=4 testers/i1904_run.sh` does it on the
board's cameras and prints each camera's lines (set `OD_IMAGE` to the board's arm64 image).
`1904-exposure` holds the mapping with seven mutations. `i1555_run.sh` forwards both pins.

**The bakeoff is unchanged, because a file is never given the pin.** Capture clock,
`OD_WINDOW_UNIT=cycles OD_SPIKE_THRESHOLD=0.006 OD_LONE_CAMERA=on testers/i1555_run.sh` with
`OD_EXPOSURE=100 OD_GAIN=4` (runs-wt-1904/bake-pin, 2026-10-27, 955 s, started at load 3.8)
against #1906's unset run of the same settings (runs-wt-1906/bake-unset, main b087835's
parent; #1906 changed nothing that scores). Every `SCORE`, `PATH`, `I1911`, `I1512` and
`I1511AXIS` line of the seven replays is the same, line for line (3,618 lines, ANSI colour,
`Processing: <ms>` and the END OF FOOTAGE wall time stripped): pooled 143..149/158 and
r18+r22 82/86 in both. Each replay's log carries the no-op line exactly once and no other line
naming the pin.

**Not measured here, and the reason this section exists:** whether a fixed exposure reduces
the "not straight" refusals (centreline scatter against the 2.5 px gate), the "rim only" and
"not a shaft" readings, and raises the share of three-camera solves on the live board. That is
the maintainer's measurement on the rig -- same box, lights on, auto against fixed -- and its
figures belong here when it is made. A fixed exposure should also make #1646's settle hold
fire less; the hold itself is unchanged.

## A corpus of live darts: every window kept, and a session graded (turnaus#1991)

**Why.** Every accuracy switch since #1905 was accepted or refused on the bakeoff's 158
fixture darts, on differences of 2 to 5. Meanwhile the live board posts thousands of darts
a day with the thrower's corrections beside them (turnaus#1786's truth line) and none of
them can be read again. This section is what was measured about that, the switch that
starts a corpus, and the grader -- and what is still missing, which is the replay itself.

**What #1787 keeps today, measured on 2026-10-15 (device/2, 3,090 darts).** `day.json`
lists 41 kept darts, all `state: kept`; they are exactly the 41 darts with a correction
(39 sector corrections and 2 `removed`), because Turnaus asks for a dart's frames when it
is corrected and the board answers from a ring of the last ten. For each there is one
**averaged settled grey 8-bit PNG per camera** and nothing else: 123 files, 49,210,445
bytes, 400,085 a picture, **1,200,255 bytes a dart**. Not the frames the average was taken
of, not for any uncorrected dart, and -- the part that decides it -- **not what the settled
picture was read against.**

**A kept dart cannot be replayed, and here is what a window reads** (`dart_processing.cpp`,
`processDartState`, from the window's close on). Per camera:

| read | what it is | in #1787's keep |
|---|---|---|
| the settled picture | the window's average (`window_frames`) | yes |
| the clean reference | #1518: the last scene the vote reconciled CLEAN, the calibration background until then; the cumulative diff, the CLEAN ceiling, #1518's reversion | **no** |
| the working background | the settled picture of the visit's previous called dart; the fresh figure, the tip, the axis fit's pixels and the reference of #1554's shadow test | **no** (it is the previous dart's settled picture, kept only if that dart was corrected too) |
| previous state, the cumulative figure one window ago, #1552's reversion memory, the tips reported this visit (#1535) | statics of the translation unit | **no** |
| the fitted board (`BoardExtent`) and the calibration the solve and the vote score through | measured at start | **no** |

So the hypothesis in the issue holds: the 123 pictures are evidence for a person and not
input for a detector. Nothing replays from them; two consecutive corrected darts of one
visit would give one fresh figure with no scalars, which is not a window.

**`OD_KEEP_WINDOWS=<directory>`, opt-in** (`src/detector/geometry/detection/window_keep.hpp`).
For every PUBLISHED dart -- named, like #1787's, when `TurnausClient::offer` mints the
reference -- the board writes the row above: `darts/<reference>.json` (per camera the three
pictures' names, the scalars, the board; the state before; the `OD_*` environment, a
credential-named one withheld; the calibration's name), `pics/<content hash>.png`, and
`calibration/<hash>.dat`, a copy of `cache/geometry_calibration.dat` as this start wrote
it. `OD_KEEP_WINDOWS_MB` bounds the directory (default 4096), oldest dart first. Pictures
are named by content because a visit repeats them, and a shared picture is dated by the
last dart that used it, so an account on disk always has every picture it names. The
scoring thread pays nine `clone()`s per published dart; hashing, PNG encoding and writing
are a writer thread's, and a writer more than eight darts behind drops the newest and says
so. Unset, a window costs one static bool and no output moves.

**What it costs.** `i1991_keep_check.cpp` prints it on every run, on a rig-20260918 frame:

| figure | bytes | how |
|---|---|---|
| one settled PNG, fixture / live | 385,844 / 400,085 | the check / 2026-10-15's 123 files |
| a three-dart visit, content-named | 4,634,943 (12 pictures, not 27) | MEASURED by the check |
| one dart, content-named | 1,544,981 fixture, **about 1.60 MB live** (x 400,085 / 385,844) | 4 pictures a dart |
| one dart if every picture were written every time | about 3.1 MB fixture, 3.2 MB live | 8 pictures a dart (6, 9, 9) |
| the real binary on rig-20260918, 20 published darts | 30,982,459: **1,549,123 a dart**, 81 pictures (4.05 a dart) | MEASURED by `i1991_rig.py` |
| a 3,090-dart day | **about 4.9 GB** content-named, 9.9 GB otherwise | arithmetic on the above |
| one marked span (2026-10-15, 486 darts) | about 780 MB | the same |

So a day does not fit the default 4 GB bound (it holds about 2,500 darts, the newest), a
32 GB card holds five or six days if told to, and **a day is not an upload**: #1787's
frame answer is base64 in JSON, one dart a request. **Not measured on the Pi:** the
writer's twelve PNG encodes a visit, and what they do to a scoring cycle beside it. That
is the first thing to measure when the switch is first set on device/2, with #1685's cycle
lines.

**On the real binary.** `testers/i1991_rig.py` pushes rig-20260918 at the Turnaus stub
with the switch set and again unset: 20 darts counted, 20 accounts, every picture and the
start's calibration on disk, no settled picture equal to its own reference in 60
camera-windows, and all 39 links from a dart to the one before it hold -- a later dart's
working background is the previous kept dart's settled picture, byte for byte. Unset, no
file and no `I1991` line; both runs pushed the same 20 sectors, which is printed and not
asserted, because two replays are not one (#1826).

**Getting a span onto a development machine: copy the directory**, for now --
`rsync -a root@<board>:<directory>/ sessions/<day>/windows/` after the session, with the
day's truth line fetched as above. No Turnaus change is needed for that and none was made.
An operator endpoint would need a chunked binary upload of roughly 780 MB a span, which is
a different route from the frame answer and its own issue.

**The grader.** `testers/i1991_grade.py --truth <line> --board | --replay <file>` grades a
day's darts and says what its truth is worth on every run: a **corrected** dart's truth is
the correction; an **uncorrected dart inside the span** (first to last standing sector
correction, #1874's span) is taken as published, which is *probably right, not certainly*
-- the marker lets some misreads stand -- so a rate over those is agreement with the
board, not accuracy; **outside the span truth is unknown and nothing is graded.** `turn`,
`removed` and inferred darts are in no rate. A replay is a file of `I1991 REPLAY ref=
sector= path= cameras= reason=` lines; every dart it reads differently from what the board
published is one `I1991 DIFF` line, as fixed / broke / moved / phantom-unread / unknown.

What the board itself scores, which is the line a replay has to reproduce and then beat
(`--board`, the saved device/2 days; `corrected_exact` is 0 by construction):

| day | span | graded | corrected | three-camera | vote path |
|---|---|---|---|---|---|
| 2026-10-13 | 6-90 | 85 | 6 | 36 (42%) | 19 (22%) |
| 2026-10-15 | 2519-3004 | 459 | 39 | 178 (39%) | 191 (42%) |
| 2026-10-16 | 8-471 | 429 | 24 | 143 (33%) | 92 (21%) |
| 2026-10-17 | 212-589 | 375 | 23 | 185 (49%) | 93 (25%) |
| 2026-10-20 | 5-93 | 89 | 10 | 26 (29%) | 40 (45%) |
| all | | **1,437** | **102** | 568 (40%) | 435 (30%) |

(2026-10-14 and -19 carry no standing sector correction, so nothing on them is graded.)
That corrects the issue's arithmetic: the days on disk hold **102 darts whose truth a
person asserted and 1,335 probably-right ones**, not thousands of corrected darts. It is
still nine times the 158, and none of it is a fixture the constants were fitted to.

**What is not built: the replay.** Nothing yet runs a kept window through the binary. It
needs (1) a seam in `dart_processing.cpp` that seats the statics from an account and runs
the close on the kept pictures (the average of one frame is that frame), (2) the scorer
handed the saved calibration -- `geometry_calibration.dat` is the build's own struct, so a
replay build whose `DartboardCalibration` differs must refuse it, as `cache::geometry::load`
does -- and (3) the `I1991 REPLAY` line. And no session on disk has windows: the switch
has to run on device/2 through one marked session of 300 darts before the acceptance
criterion "replays and reproduces what the board published" can be asked at all. What a
kept window cannot replay, by construction: anything before the close -- the settle, the
exposure hold, which frames were averaged -- and a window that published no dart.

**The rule, from the day the replay exists.** A default changes on the corpus's rows --
`fixed`, `broke` and `moved` inside marked spans, with `broke` on uncorrected darts read
as the caution it is -- and not on the 158 alone. Until then the 158 are what there is,
and a 2-to-5-dart difference on them is a hypothesis.

## The wire-crossing census (turnaus#1992): how the board is fitted, where its crossings land on all nine cameras, what a joint fit would buy -- and `OD_RING_CENSUS`, the rings said at start, opt-in

**How the board is fitted today, read from the source.** One camera's map
(`board_model::fitBoardToCamera`, the `BoardFit` every dart is carried through by
`boardPointOf` -- the solve in `entry_intersection.hpp`, `scoreFromModel`, the `I1647FIT`
line) is #1467's construction and no solver: the ray-traced outer-doubles **mask** ellipse
(five numbers, from up to 120 rays) is the unit circle, the detected bull (two, an integer
pixel) is the origin, and that pins the projective map up to a rotation; the comb's offset
(one) comes from the wire candidates, and the millimetre scale (one) from the two doubles
marks (#1499). **Nine numbers, none of them a wire crossing.** The twenty boundaries on a
calibration are *generated* from that plane (`wire_model.hpp`), so no stage of the detector
locates a crossing at all, and the solvePnP that does build "ring-wire intersections"
(`perspective_processing.cpp`) lays them on that same ellipse at image angles and feeds
nothing that scores (#1906). The per-ring residuals the start-up line already prints
(`Camera N board model [...]: residuals ... [held-out] ...`, `fitBoardToCamera`'s `story`)
are of the mask's traced ring edges against that map -- and #1553 already reads those as
bloom, which they are (below).

**The instrument.** `testers/i1992_crossing_census.py --frames <dir> --fits <tag>=<replay
log>`. The detector's own map is the `I1647FIT` of a real replay of the same clip (here
#1906's `runs-wt-1906/bake-unset`, the `-open` replays). The four band edges are taken along
720 rays from the bull at **half the band's own height** on that ray, the band sought within
9 mm of where the map puts it (the map says where to look and is in none of the points);
each ring is a trimmed conic. The twenty bed-boundary luminance edges are i1560's wire
tracer, imported. A crossing is a line through one wire's trace points near a ring, met with
that ring's conic -- interpolated at the treble pair, **extrapolated 5-10% of a radius at
the doubles pair** -- 80 at most, split into radial (+ = read further out than the ring is)
and tangential mm. A **band's middle** is the mean of one wire's two crossings of one band
(103 and 166 mm by the spec), 40 at most. `testers/i1992_frames.cpp` makes the frames (the
30-frame mean of each clip's opening; the image has no ffmpeg). rig-20260922 camera 2's
opening has a dart standing in the 1/18 treble; its rays are trimmed with the rest.

**The prediction, committed before the count (fb20565):** (a) the logged -3 / +2 mm ring
residuals are the mask's bloom, and a crossing would instead sit about +0.7 mm OUT on both
treble edges, which is what kappa = -2.45e-7 does to a map scaled on the doubles; (b) the
angles carry as much error as the radii; (c) a homography through every crossing takes most
of it, the radial term adds tenths, held-out under 1 mm rms; (d) kappa is not resolved per
camera. **Result: the bloom half of (a) held and its sign did not -- every camera reads
both treble edges INWARD; (b) did not hold -- the radii are worse; (c) held with no lens
term; (d) held in an unexpected way -- nine cameras agree on a kappa of the other sign, and
the board's paint explains it better.**

**Two counts, and why the first is not the census.** The first run used i1560's ring
extraction as it stands, which cuts every ray at one fixed bandness (26): seven of nine
camera-fixtures' ring conics scattered 4-6 px and gave 47-66 crossings whose "residuals"
were tens of millimetres of extraction failure, and on the two that read (camera 2 of
rig-20260922 / 29) every band came back widened 2.3-2.8 mm -- the same bloom the mask has
(`runs-wt-1992/census-1.txt` .. `-3.txt`, `--edges threshold` reproduces it). A fixed cut
moves out as a band brightens. The half-height edge does not, and with it **all nine read:
72-80 crossings of 80, ring conics 0.61-1.30 px rms, wire traces 0.11-0.23 px about their
lines** (`census-5.txt`). The band now reads 8.2-8.9 mm wide at the treble. Everything below
is that count.

**The census: today's map, mm.** `all` is every crossing, rms. `middle` is the radial
residual of the band's middle split into the part that is the same all the way round and
the amplitude of the part that turns once with the angle (a tilt or a centre). `ring alone`
is the outer-doubles edge's 450-690 points through the map with no wire in it and nothing
extrapolated, the same split.

| fixture cam | crossings | all: radial / tangential rms | treble middle: all round / turning | doubles middle (extrap.) | outer doubles, ring alone | fitted centre off the bull, px |
|---|---|---|---|---|---|---|
| r18 1 | 80 | 4.32 / 1.55 | -2.88 / 1.48 | -3.30 / 5.31 | -2.40 / 4.60 | +0.0, -1.4 |
| r18 2 | 72 | 4.54 / 2.16 | -3.17 / 1.39 | -3.63 / 5.98 | -2.48 / 4.60 | -0.2, -1.5 |
| r18 3 | 80 | 3.04 / 2.06 | -1.99 / 1.47 | -2.15 / 3.85 | -1.53 / 3.93 | -3.8, -1.0 |
| r22 1 | 74 | 1.27 / 1.39 | -1.01 / 0.48 | -0.35 / 1.38 | +0.30 / 1.69 | +0.2, -1.3 |
| r22 2 | 80 | 2.08 / 1.10 | -1.70 / 0.60 | -1.40 / 2.13 | -0.93 / 2.32 | -0.3, -0.7 |
| r22 3 | 76 | 5.15 / 2.34 | -3.40 / 2.59 | -3.74 / 6.70 | -1.87 / 4.25 | -3.2, -0.7 |
| r29 1 | 80 | 1.51 / 1.24 | -1.18 / 0.64 | -0.70 / 1.73 | -0.13 / 1.96 | +0.5, -1.0 |
| r29 2 | 76 | 2.25 / 1.30 | -1.83 / 0.64 | -1.62 / 2.03 | -1.15 / 2.23 | +0.3, -0.9 |
| r29 3 | 72 | 3.94 / 2.01 | -3.05 / 1.37 | -3.08 / 4.90 | -1.67 / 3.34 | +0.1, -1.0 |

- **Every camera reads the treble band 1.0-3.4 mm nearer the bull than it is**, all the way
  round, both edges (inner -1.1..-4.2, outer -0.9..-3.7 on the ring alone). That is the
  direction of #1936's losses -- a dart just inside the treble read as the single below it
  -- on fixtures; the live board is not measured here.
- **The larger error turns with the angle, and it is at the doubles**: 1.4-6.7 mm of
  first harmonic on the doubles middle, 1.7-4.6 mm on the outer-doubles edge with no wire in
  it, against 0.5-2.6 mm at the treble. That is a tilt, not a scale and not a lens: on the
  three worst cameras one side of the outer doubles edge is read 6-7 mm inward. The map
  is *built* from that ring -- from the mask's trace of it.
- **The sealed line's own numbers are bloom plus this.** The mask reads the same cameras'
  treble at -2.9..-7.2 inner and -1.4..+3.1 outer (the same replays' start-up lines): a band
  10-18 mm wide. The middle of those is -0.7..-3.0 mm, the same sign as here.
- The radial error (1.3-5.2 mm rms) is larger than the tangential (1.1-2.3) on eight of
  nine.

**One homography through the band middles (36-40 a camera), rms mm.** `held out` fits the
odd wires and reads the even, then the reverse, pooled.

| fixture cam | today: radial / tangential | kappa 0, in-sample | kappa 0, held out | held out, treble middle: median / rms | kappa -2.45e-7 (#1560), held out radial | kappa fitted (in-sample radial) | held out radial | kappa 0, treble's middle fitted: mm (radial rms) |
|---|---|---|---|---|---|---|---|---|
| r18 1 | 4.32 / 1.55 | 0.55 / 0.92 | 0.56 / 1.59 | -0.53 / 0.62 | 1.27 | +1.99e-7 (0.16) | 0.19 | 102.20 (0.25) |
| r18 2 | 4.54 / 2.16 | 0.56 / 0.99 | 0.57 / 1.77 | -0.62 / 0.67 | 1.32 | +1.68e-7 (0.21) | 0.25 | 102.15 (0.22) |
| r18 3 | 3.04 / 2.06 | 0.48 / 1.10 | 0.50 / 2.07 | -0.44 / 0.50 | 1.22 | +1.42e-7 (0.19) | 0.23 | 102.35 (0.29) |
| r22 1 | 1.27 / 1.39 | 0.53 / 0.95 | 0.55 / 1.37 | -0.47 / 0.66 | 1.29 | +1.21e-7 (0.28) | 0.31 | 102.20 (0.22) |
| r22 2 | 2.08 / 1.10 | 0.55 / 0.87 | 0.55 / 1.45 | -0.59 / 0.64 | 1.47 | +1.18e-7 (0.25) | 0.26 | 102.15 (0.21) |
| r22 3 | 5.15 / 2.34 | 0.65 / 1.21 | 0.66 / 2.19 | -0.83 / 0.79 | 1.36 | +1.41e-7 (0.39) | 0.38 | 101.90 (0.11) |
| r29 1 | 1.51 / 1.24 | 0.50 / 0.86 | 0.50 / 1.35 | -0.51 / 0.57 | 1.27 | +1.20e-7 (0.22) | 0.23 | 102.25 (0.22) |
| r29 2 | 2.25 / 1.30 | 0.54 / 0.89 | 0.55 / 1.58 | -0.63 / 0.60 | 1.50 | +1.34e-7 (0.22) | 0.23 | 102.20 (0.22) |
| r29 3 | 3.94 / 2.01 | 0.68 / 1.25 | 0.70 / 2.39 | -0.78 / 0.87 | 1.47 | +1.78e-7 (0.35) | 0.38 | 101.90 (0.14) |

(`today` is the 80-crossing row above, for scale; the fits are on the middles.)

**What held and what did not.**

- **The issue's hypothesis holds, without its lens.** A projective map fitted to the
  crossings reads the held-out wires' radii to **0.50-0.70 mm rms on all nine cameras**,
  the treble middle to 0.50-0.87, against 1.3-5.2 mm today -- with kappa 0.
- **#1560's kappa makes every camera worse** (held-out radial 1.22-1.50 mm, from
  0.50-0.70). A kappa fitted per camera is **positive on all nine, +1.2e-7..+2.0e-7**, and
  takes the radial residual to 0.19-0.38 mm held out. #1905 asked for this sign after the
  dart axis got no straighter under -2.45e-7.
- **But a kappa fitted on two radii is one number about the treble against the doubles,
  and the paint says it better.** Leave kappa at 0 and let the treble band's middle be
  somewhere other than 103 mm: **nine cameras put it at 101.90-102.35 mm** (six of them at
  102.15-102.25) with 0.11-0.29 mm rms -- as good as the fitted kappa or better, and tighter
  across cameras whose boards sit at different places in the frame. These crossings cannot
  tell a +1.5e-7 lens from a treble band painted 0.8 mm inside the spec's middle (or a
  doubles band 1.3 mm outside it); a board's bands need not be centred between its wires,
  and nothing here locates a *wire*. Either way the residual the issue wanted a distortion
  term for is 0.5 mm, it has the sign of pincushion, and it is not #1560's.
- **The angles do not improve.** Held-out tangential is 1.35-2.39 mm rms, where today's
  comb reads 1.10-2.34 on the same crossings; in-sample 0.86-1.25. Twenty wires' angles
  from twenty fitted points predict the other twenty no better than the comb does, and the
  floor near 1 mm is the bed's luminance edge or the spider's own tolerance.
- **The detected bull is 0.7-1.5 px below where the fit puts the board's centre on all
  nine**, and 3-4 px to one side on camera 3 of rig-20260918 / 22. The map takes the bull
  as its origin and the bull's offset in the doubles ellipse as its whole tilt.

**`OD_RING_CENSUS=on`: the rings, said at start (`ring_census.hpp`).** The census's `ring
alone` rows need no wire, so they are in the detector: each passed look prints one more
line after its `board model` line,

`Camera 3 rings at half height (#1992): the treble ring's inner edge -4.2 mm all round, 2.7
mm turning with the angle (629 rays, 1.3 mm rms left); the treble ring's outer edge -3.5 mm
all round, 2.3 mm turning ...; the doubles ring's inner edge -3.2 mm all round, 3.6 mm
turning ...; the doubles ring -1.8 mm all round, 4.2 mm turning ... -- each band's own edge
on 720 rays, through this map; + is read further out than the ring is`

(rig-20260922 camera 3, the opening). The edges are found as the census finds them -- half
the band's own height on each ray, sought within 9 mm of where the map puts the band -- and
carried through `BoardFit::plane.Hinv`; a point more than 2 mm off the median of its eleven
neighbours in angle is dropped, then anything past three sigma of the mean-and-turn fit; a
ring with under 180 of the 720 rays is `not read`, by name. Under `--reuse-calibration` the
start looks at no board, so the line is said there of that start's own frames through the
cached map, as `Camera N (cached map) rings at half height ...` -- a nudged camera on a
cached map is the fault it would show. **Measurement only**: nothing reads the reading, no
fit, no score and no cache byte moves; unset, empty or any word but `on` is off and nothing
in it runs. `i1555_run.sh` forwards it.

On the real binary (dev build, `OD_SEEK_VIDEO=off OD_MAX_CYCLES=40`, 2026-11-14,
`runs-wt-1992/ringline`): 3 / 8 / 12 lines on rig-20260918 / 22 / 29 (one per passed look),
agreeing with the python census's `ring alone` rows to 0.1 mm on the same cameras (r18
camera 1: -3.3 / 1.1, -3.0 / 1.7, -3.4 / 3.2, -2.4 / 4.7 against -3.33 / 1.18, -3.00 / 1.72,
-3.36 / 3.18, -2.40 / 4.60). rig-20260929 camera 3's ten looks read its treble at -3.0..-4.1
mm all round and 1.2..3.7 mm turning: the looks are not one map. Unset on the same three
clips prints none, and the two logs differ, the ring lines apart, in five lines a run each
that are the run's own (three `CAPANCHOR` host times, the cycle budget's `loop_ms`, and the
token or the restart's due time). A second start under `--reuse-calibration` in
rig-20260918's run directory printed the three `(cached map)` lines with the fresh look's
numbers; unset, none (`runs-wt-1992/ringcache-1`). **Not run: the bakeoff off / on** -- the
switch adds log lines and feeds nothing, and the comparison above is 40 cycles a clip, not
the seven whole replays.

**What it is for.** Switched on at Pelipaikka it answers #1936's premise on the live board
without a replay: whether the cameras that lost trebles read the treble ring inward, and by
how much, before a dart is thrown. On these fixtures it names rig-20260922 camera 3 (the
doubles ring turning 4.2 mm) at its first look.

**What was not built, and why.** No switch that changes the fit. The fit this census argues
for is not the one the issue describes: it wants no radial term, and its input is the frame
(band edges at half height), which `fitBoardToCamera` never sees -- it is pure over
`DartboardCalibration` and recomputed at five call sites, so a refitted map has to be
carried on the calibration and through the cache (#1330), with the cache refusing a
calibration written under the other setting. That is a slice of its own and it needs both
bakeoffs. The 2026-10-23 darts were not re-read (no replay of that session exists, #1991).
`OD_UNDISTORT` (#1905) is untouched and independent: it bends the dart's axis by #1560's
kappa and leaves the map alone; this census says that kappa has the wrong sign for the
board's rings, which is the experiment #1905 named (`OD_UNDISTORT=+1.5e-7`) and nobody has
run.

**What to build next, in order, each measurable against this census.**

1. *Read the line on the live board.* `OD_RING_CENSUS=on` for one evening at Pelipaikka,
   and the day's log beside its truth line (#1991's grade): do the cameras and looks with
   the treble read furthest inward lose the trebles?
2. *The refit, behind a switch.* The projective map through the four rings' half-height
   edges (circles fix the plane and its centre without the bull; the comb keeps the
   rotation), kappa 0, treble radii as the spec has them. Acceptance: `OD_RING_CENSUS`
   reads every ring within a millimetre all round and turning on all nine, this census's
   `today` column falls to its `kappa 0` column, then the bakeoff off / on.
3. *Only then* the question of 102.2 against 103 mm -- which is a question about where the
   treble's **wires** are, and wants a wire locator (the spider is a bright ridge; this
   census reads paint).

**Tested** by `1992-crossings` (`testers/i1992_check.sh`, python in the image, no detector
binary): the census's arithmetic on a planted homography and kappa and a drawn band --
fourteen named checks -- and four mutations of a scratch copy, each predicted by name and
each turning exactly those red: the radial sign flipped (`residual: sign and split`,
`holdout: a doubles-only flat fit reads the treble outward`); undistort a no-op (three
`lens:` checks and `holdout: the even wires are predicted from the odd`); the naming one
wire on (`naming:`); the band's edge taken at 0.3 of its height (`edges: half height reads
the edges of a band, bright or dim`). The measurement itself is an instrument and is not
registered: about a minute for the nine frames. And by `1992-ringline`
(`testers/i1992_ring_check.sh`, 36 s, four compiles of `ring_census.hpp` against OpenCV):
`testers/i1992_ring_check.cpp` draws a board through a known map with the treble band 2 mm
inward all round and the doubles band turned 3 mm with the angle, and reads back -1.95 /
-2.06 and 3.02 / 2.97, the same at a third of the brightness; the parse, the default, the
line's words and a black frame. Three mutations of a scratch copy of the header, each
predicted: the edge at 0.3 of the height (5 labels: `treble:` `doubles:` `width:` `dim:`
`story:`), the residual's sign (3: `treble:` `dim:` `story:`), unset reading on (2: `parse:`
`default:`).

## `OD_RING_REFIT` (turnaus#1997): the map refitted through the four rings, opt-in -- the rings come right, and the fixtures' darts do not

**What it is.** `OD_RING_REFIT=on` (or `bloom`): after today's fit, each passed look's map
is corrected by one projective map of the board plane, least squares, so that the four ring
edges `ring_census.hpp` measures (half the band's own height, 720 rays) sit on the spec's
99 / 107 / 162 / 170 mm (`ring_refit.hpp`). No lens term. The correction is fitted with no
rotation in it and `fitBoardToCamera` re-fits the comb's offset to the calibration's own
twenty boundaries through the refitted plane, so the comb keeps the rotation. The refitted
map rides on `DartboardCalibration::ringRefit` and every `fitBoardToCamera` of that
calibration builds it -- the solve, `scoreFromModel`, `I1647FIT`, the `OD_RING_CENSUS` line.
The vote path's per-ring ellipses are untouched. One line a look says which happened:

`Camera 3 ring refit (#1997): the map refitted through 2739 edge points of the four rings,
1.18 mm rms about the spec's radii, no lens term; the treble scored at the spec's own edges`

and the `board model` line is said again of the map that will score. `on` drops #1553's
bloom adjustment on a refitted camera (the treble boundary moved to the mask's traced
edge); `bloom` keeps it, so the two can be told apart on one binary. Unset, empty or any
other word is off and nothing in it runs. `i1555_run.sh` forwards it.

**A camera whose rings do not read keeps today's map and says so**: a ring read on under
180 rays, an arc of more than 90 degrees missing from a ring, a fit that does not settle,
or the census still reading a ring more than 2.0 mm off all round or 1.0 mm turning through
the refitted map. On the fixtures that happened on three of rig-20260929 camera 3's ten
opening looks (`an arc wider than 90 degrees is missing from the doubles ring (92
degrees)`); its other seven refitted. **So one camera's looks are not all on one map**, and
which is sealed decides. The live Pi's clipped camera 2 was not measured.

**It assumes the spec's radii, and does not fit the treble's.** 102.2 against 103 mm
cannot be told from these edges (#1992) and is not fitted. A band's two half-height edges
are taken for its two wires.

**The rings, with the switch on** (`OD_RING_CENSUS=on OD_RING_REFIT=on`, dev build,
`OD_MAX_CYCLES=40`, `runs-wt-1997/ringline/on2-*`; the opening window, mm, all round, and
the largest turning of the four):

| fixture cam | treble inner / outer | doubles inner / outer | turning, at most | today (#1992's census): treble middle all round, outer doubles turning |
|---|---|---|---|---|
| r18 1 | -0.8 / -0.2 | -0.6 / +1.2 | 0.2 | -2.88, 4.60 |
| r18 2 | -0.9 / -0.3 | -0.4 / +1.1 | 0.4 | -3.17, 4.60 |
| r18 3 | -0.9 / +0.1 | -0.8 / +1.2 | 0.3 | -1.99, 3.93 |
| r22 1 | -0.7 / -0.4 | -0.3 / +1.0 | 0.3 | -1.01, 1.69 |
| r22 2 | -0.9..-0.8 / -0.3..-0.2 | -0.5 / +1.1 | 0.2 | -1.70, 2.32 |
| r22 3 | -1.3 / -0.2 | -0.5 / +1.4 | 0.6 | -3.40, 4.25 |
| r29 1 | -0.6 / -0.4 | -0.4 / +1.0 | 0.2 | -1.18, 1.96 |
| r29 2 | -0.9 / -0.3 | -0.5 / +1.1 | 0.2 | -1.83, 2.23 |
| r29 3 (7 looks of 10) | -1.2 / -0.4..-0.3 | -0.7..-0.6 / +1.5..+1.6 | 0.5 | -3.05, 3.34 (the three looks kept read the treble's inner edge -3.6..-4.0) |

The dev windows read the same to 0.1 mm (r22 camera 3 +1.5, r29 camera 3 +1.6 at the
doubles). **Turning is under 0.6 mm on every camera: the tilt is gone.** **All round is
not within the millimetre the issue asked, and the exceptions are one pattern, not nine
faults**: the doubles ring's outer edge reads +1.0..+1.6 on every camera (past 1.0 on seven
of nine) and the treble's inner edge -0.6..-1.3 (past 1.0 on r22 camera 3 and r29 camera
3). The doubles band reads 9.3-10.3 mm wide where the spec's is 8 and the treble sits about
0.9 mm in of the doubles -- #1992's 102.2 against 103. That is the board's paint against
the spec's radii and no projective map removes it; a 1.0 mm all-round bound refused seven
cameras of nine for it, which is why the bound in the code is 2.0 (`kAllRoundMm`).

**The bakeoff** (`OD_WINDOW_UNIT=cycles OD_SPIKE_THRESHOLD=0.006 OD_LONE_CAMERA=on
testers/i1555_run.sh`, capture clock, 2026-11-14, `runs-wt-1997/bake-{unset,on,bloom}`):

| | r18+r22 | wrong / undetected | scoring phantoms | r29 (ordinal) |
|---|---|---|---|---|
| unset | **82/86** | 3 / 1 | 0 | 61..67/72 |
| `on` | **79/86** | 6 / 1 | 0 | 62..68/72 |
| `bloom` | **81/86** | 4 / 1 | 0 | 62..68/72 |

Unset is `runs-wt-1906/bake-unset` line for line: the 937 census lines are identical and
every replay's log differs from it only in its own clock (`Processing: N ms`, the three
`CAPANCHOR` host times, the footage's wall milliseconds).

Every dart whose published score or geometric reading moved, radius before and after:

| replay, window | thrown | unset | `on` | `bloom` |
|---|---|---|---|---|
| r18 dev 17 (v5.1) | S15 | T15, 96.30 | **S15, 97.13: fixed** | T15, 97.13 |
| r18 opening 17 (v5.1) | S15 | T15, 95.67 | **S15, 97.26: fixed** | T15, 97.26 |
| r18 opening 22 | S7 | S7, 157.97 (geometry) | S7 by the vote: the solve refuses, near-parallel 12.5 deg against 15 | the same |
| r22 dev 2 (v2.2) | T9 | T9, 107.08 | **S9, 108.50: lost** | T9 |
| r22 dev 3 (v2.3) | T8 | T8, 97.35 | **S8, 95.75: lost** | **S8, 95.75: lost** |
| r22 dev 23 (v7.3) | T9 | T9, 106.35 | **S9, 107.26: lost** | T9 |
| r22 opening 4 (v2.2) | T9 | T9, 107.59 | **S9, 108.47: lost** | T9 |
| r22 opening 25 (v7.3) | T9 | T9, 106.39 | **S9, 107.22: lost** | T9 |
| r29 dev 9, opening 9 (v3.1) | S13 | S6, 92.61 / 92.95 at 90.2 / 90.0 deg | **S13, 93.32 / 93.35 at 89.7 / 89.8: fixed (wedge)** | the same |
| r29 opening 42 (v11.2) | S17 | S17, 149.86 at 163.07 deg | **S2, 150.79 at 162.00: lost (wedge)** | the same |

r22 v8.1 (T1, 99.03 / 99.02 mm, the dart #1936 worried about) stays T1 and moves out to
101.52 / 101.46. Across all solved darts the radius moves out by a median 0.1-0.8 mm a
replay and by up to 7.1 mm (r22 dev window 5, S20 from 152.5 to 159.6, on the side #1992
found read 6-7 mm inward); tangentially by a median 0.3-1.0 mm.

**Against the prediction (f2f4f0b, before any bakeoff).** Held: r18 v5.1 fixed under `on`
in both windows (predicted about 97.4 and 98.1 mm; 97.13 and 97.26) and not under `bloom`;
r22 v8.1 stays T1 further from the wire; the four T9 readings at 106.35-107.59 pass the
spec's 107 under `on` (predicted at least two; all four); about 80/86 under `on` (79).
Did not hold: r22 dev window 3 was predicted to move OUT too little and it moved IN 1.6 mm,
so it is lost under `bloom` as well (81, not 82); and "no wedge call moves" -- three do,
on r29: the dart fixed in both windows sat 0.03-0.4 mm of arc from its wire, and the one
broken sat 2.8 mm inside S17 and was moved 2.8 mm, onto the wire.

**What this says.**

- **The hypothesis that the refit recovers #1936's trebles is not supported on the
  fixtures.** With the rings right to a millimetre, three thrown trebles on rig-20260922
  solve OUTSIDE the band: T9 at 107.2-108.5 mm twice over, T8 at 95.75. They are trebles
  today because #1553 scores the treble at the mask's traced edges (the band 10-18 mm wide)
  and because today's map reads 1-3 mm inward. The solved entry's own sigma on these darts
  is 4-5 mm (`I1512ENTRY sigma=`); the map's error was inside it.
- **The one dart the refit fixes is a single read as a treble** (r18 v5.1), and it is
  fixed by dropping the bloom adjustment on a right map, not by the map alone.
- **Wedge calls move, both ways.** The rings do not constrain rotation (#1992) and the
  comb re-fitted through a refitted plane is not the same comb.
- **The solve's conditioning moves too**: one dart falls from the geometry path to the vote.

**The cache.** `DartboardCalibration` grew by the map, last (560 to 728 bytes), and
`utils/cache.hpp` stamps every record with the setting it was written under. A cache is
read only under its own setting; otherwise, by name (`runs-wt-1997/cache.log`, the real
binary):

`Calibration cache was written with OD_RING_REFIT on and this start runs with OD_RING_REFIT
unset: its maps are not the ones this start would fit, so it is not read. Recalibrating.`

A cache from before the change (560-byte records) is still read with the switch unset --
`Loaded 3 calibrations from cache` on issue-1992's own `ringcache-1` -- and refused under
`on` as `written with OD_RING_REFIT unset`. So **a window kept before this change
(`window_keep.hpp` copies the `.dat` raw, #1991) still reads**; one kept after carries the
maps and the setting. With the switch unset the file is 168 bytes a camera longer than it
was (2200 for three cameras, from 1696) and a build from before this refuses it by size.

**Tested** by `1997-refit` (`testers/i1997_refit_check.sh`, five compiles with
`wire_model.cpp`, no detector binary): a board drawn through a known map and seen wrong the
way the census found the rig (doubles 2% large, the bull three pixels off) -- thirteen
labels -- and four mutations of a scratch copy of `src/`: the refit computed and not
applied (`rings:` `darts:` `wedge:` `bloom:`; first predicted as three, `wedge:` was not
foreseen), a cache from the other setting accepted (`cache:`), unset reading on (`parse:`
`default:`), any arc allowed missing (`clipped:`).

**Not built, not measured.** The default: unset, the maintainer's call, and these rows
argue against `on`. The live board. A refit of the vote path's ellipses. `1450-seal` is red
on this branch by its own rule -- it fails on any diff to `geometry_calibration.hpp`
against main -- and says `boards will recalibrate`, which is true of a cache read by an
older build and not of an older cache read by this one.

## A kept window, closed again by the current binary (turnaus#1995)

**Why.** #1991 put every published dart's window on disk and built the grader; nothing read
a window back, so no change could be graded on a kept dart. This is the reader.

**How it is asked for.** `opendartboard --replay-windows <directory>`, and nothing else
reaches it: no `OD_` switch, no camera, no calibration, no stub, no socket, no one-board
claim; it prints and exits (0 every account closed, 1 any refused, 2 none found). A board
that is scoring never runs a line of it, and **`processDartState` was not edited**: the seat
is a new function beside it, `dart_processing::closeKeptWindow`, which puts every static the
close reads back to what a fresh process holds, seats what the account kept (state before,
the cumulative figure one window ago, #1552's memory, the tips reported this visit, the
working background, the clean reference, the board's state), and then calls
`processDartState` once with the settled picture as the one frame of a window one frame
long -- so the average is the picture and the #1687 area is cut as the live window cut it.
`GeometryDetector::replayKeptWindows` then hands the result to `processScore` with the kept
calibration, `OD_CAMERA_WEDGES` applied to it as a start applies it. Reset first, seat
second, on purpose: a replay walks a visit in order, and what dart 1's close leaves in a
static is usually what dart 2's account says, so without the reset a seat that was never
made is covered by the dart before it.

**The line.** One a dart, plain, on stdout, in the shape `i1991_grade.py --replay` reads,
with five fields after it that the grader ignores:

`I1991 REPLAY ref=01M7DE5W4BBZCQ9WHAK2XCDSSC sector=S19 path=geometry cameras=1,3 reason=-
window=2 state=DART_1>DART_2 radius=0.3218 angle=193.0621
cannot=reversion-clock,before-close,unpublished-windows`

`reason` is `-`, or why no dart is on the line: `no-dart-called`, `read-as-takeout`,
`calibration-refused`, `calibration-cameras`, `picture-missing`, `picture-altered`,
`account-unreadable`, `account-version` -- each with an `I1991 REPLAY-REFUSED` line in words.

**What a replay cannot reproduce, said on every line (`cannot=`).** Always:
`reversion-clock` (`last_reversion_clean_ms` is a reading of the motion clock; the replay
holds "no END yet", so `OD_BODY_WINDOW`'s too-soon clause never holds a replayed dart),
`before-close` (the motion event, the frames the average was taken of, exposure), and
`unpublished-windows` (a window that called no dart has no account; what it left is in the
next account's references, so that dart replays, but the window cannot be asked). Where it
applies: `derived-anchor:N` (camera N cannot read its wedge from its own calibration and the
scorer leans on #1486's anchor derived from earlier darts, a static of `score_processing.cpp`
no account holds; the replay derives it again from the darts replayed before, which is the
same only if the directory starts where the session did), `board:N` (the account's board is
not the kept calibration's -- a `--reuse-calibration` start that set a camera aside),
`switches:A+B` (an `OD_` switch the board ran under and the replay did not, or the reverse;
they are read once a process, so the caller sets them from the account), `reread-hold`
(`OD_REREAD_HOLD=on`: its memory is a clock, and a dart it held was never published and has
no account).

**Is the account enough? Measured, on rig-20260918: yes.** Nothing was added to what
`OD_KEEP_WINDOWS` keeps.

| directory | accounts | read as pushed: sector, path, cameras, radius and angle to four places | differing |
|---|---|---|---|
| `runs-wt-1991/1991/windows` (kept by #1991's binary, before #1997) | 20 | 20 | 0 |
| `runs-wt-1995/1995/windows` (kept by this binary, 2000 cycles) | 20 | 20 | 0 |

"As pushed" is the body the Turnaus stub counted for the same reference (the first row's
from that run's own `TURNAUS: COUNTED` log lines): 13 geometry and 7 vote darts, two of them
`None`. The replay of 20 darts takes under five seconds. The three cameras of this rig each
anchor themselves, so `derived-anchor` never appears here and **that static is unmeasured**;
no window on this clip reads a reversion (`reversion_memory` and a falling
`previous_board_change` are seated and **not exercised**), and `OD_BODY_WINDOW`,
`OD_REREAD_HOLD`, `OD_HELD_REBASE`, `OD_CAMERA_WEDGES` and `OD_RING_REFIT=on` were not run.

**The calibration is the build's own struct, held to the size the file states.** The reader
(`window_replay.hpp`) writes no size: a record stating `sizeof(DartboardCalibration)` is
read; one stating `kCalibrationRecordBytesBefore1997` (an `offsetof`, #1997) is read without
the ring refit's tail, as `utils/cache.hpp` reads a cache -- which is how the first row
above, a 560-byte-record file, replays on a 728-byte build, and the run says so
(`I1991 REPLAY-CALIBRATION ddcc51e046d2b524 cameras=3 records=before-the-ring-refit`). Any
other stated size refuses every dart that names the file, with both numbers:

`I1991 REPLAY-REFUSED calibration=... the kept calibration ....dat states records of 736
bytes and this build's DartboardCalibration is 728 bytes (560 before its ring refit, which
is also read): another layout of the struct, so it is refused rather than read at the wrong
offsets`

A record written under the other `OD_RING_REFIT` is refused by name too (written, not run).
A picture read back is hashed again and held to its own name.

**Tested** by `1995-replay` (`testers/i1995_run.sh`, 201 s at load about 2 with both
mutations, one rig run of 2000 cycles): 21 checks -- the table's second row, the `cannot=`
tokens on all 20 lines, the kept directory untouched by the replay, the altered record size
(20 of 20 `calibration-refused`, both sizes read from the run), a removed settled picture
(the 2 darts naming it `picture-missing`, the other 18 as pushed) -- and two mutations, each
an incremental rebuild of a copy of the tree inside the container:

- *M1, the working background not seated.* Predicted: red, naming the first dart pushed on a
  board already holding one, in radius and angle at least; the darts with no working
  background unmoved. **Held**: that dart read `cameras 1,3->1,2,3; radius 0.3218->0.3309;
  angle 193.0621->191.7849` (its sector did not move, which is why the check holds five
  fields); 13 of 20 moved, 6 in sector, and none of the 7 with no working background.
- *M2, the stated record size not held to the struct.* Predicted: the altered file is read
  and no dart refused. **Wrong in its mechanism**: the mutant believes the stated size and
  runs off the end of the file, so all 20 are still refused -- as `ends before its records
  do`, naming neither size. The check went red on the naming, which is what it holds.

**Not run, not met.** #1991's criterion -- a marked live session of 300 darts or more
replayed -- **stays open**: no board has run with `OD_KEEP_WINDOWS`, and the rig clip is a
fixture, not a substitute. Unset byte-identity was argued, not measured (no line of the
live path changed; `--help` gains three lines). The whole `run_all.sh`, the bakeoff, and the
hand-linked testers other than `1510-fitcensus` were not run. The grader was not run on a
replay of a marked day, because there is none.

## `OD_FUSE` (turnaus#1994): a camera's tip as a weak point constraint in the solve, opt-in -- the census first

**Why.** A dart is published by the geometric solve of the cameras' lines or, where that
refuses, by a vote on the score strings each camera read from its own tip; the two share no
evidence. #1994 asks for one weighted solve, and for the bound on what any such fusion can
gain to be counted **before** it is built. The census was committed first (f38e7e7).

**The census, fixtures** (`python3 testers/i1994_census.py --bakeoff <1555 dir>`, over
`runs-wt-1997/bake-unset/1555`, today's baseline, 82/86 and 61..67/72; the pin replay left
out). 147 graded rows over the six replays, 8 wrong (5 darts, three of them wrong in both
windows); the undetected dart and visit 12's three ambiguous ones are not readings and are
in neither count. Each row has an **evidence class**: what a fused solve could add.

| class | what it is | right | wrong |
|---|---|---|---|
| L3 | three lines solved it; no camera is left out | 75 | 4 |
| L2+T | two lines, and the third camera placed a tip on the board | 20 | 0 |
| L2 | two lines, the third camera placed no tip on the board | 14 | 1 |
| L1+T | one line (no solve today) and another camera's tip | 16 | 0 |
| L1 | one line, no other tip | 9 | 0 |
| T2+ | no line, two or more tips on the board | 4 | 3 |
| T1 | no line, one tip | 1 | 0 |

The wrong rows, and what separated the camera that was right from the ones that decided:

| row | thrown, published | class | each camera's own reading | what separated them |
|---|---|---|---|---|
| r18 v5.1, both windows | S15, T15 (geometry) | L3 | cam 2 S15, cam 3 T15, cam 1's tip off the board (r 292) | nothing a weight can see: the entry is 1.5 mm inside the treble's wire, cam 2's and cam 3's lines sit -1.7 and +1.7 mm either side of it, and cam 2's straightness is in the middle (0.79 px of 0.59, 0.79, 2.43). The tips' radii are 94.9 and 98.7 |
| r29 v3.1, both windows | S13, S6 (geometry) | L3 | cam 2 S13, cam 3 S13, cam 1's tip off the board (r 286) | the entry is 0.36 and 0.03 mm past the wedge wire; both placed tips are 6-12 mm inside S13. The two cameras that read it right also gave lines, so their tips are not in the solve |
| r29-dev v9.3 | T19, S19 (geometry) | L2 | cam 2 T19, cam 3 S19 | two lines, entry 3.3 mm from the ring wire; cam 1 is not straight at 39.7 px and its tip is at r 259, off the board |
| r22-dev v7.2 | S3, S19 (vote) | T2+ | cam 1 S19 (0.8 mm from the wire), cam 2 S3 | the two tips are 32 mm apart in radius alone (22.5 and 54.6); every axis is not straight (3.3-5.3 px) |
| r29 v10.3, both windows | S17, S3 (vote) | T2+ | cam 1 S3, cam 2 S3, cam 3 S17 (dev) / S2 (opening) | three tips at r 40, 29 and 65, all within 2 mm of a wedge wire; every axis not straight |

**The fixtures' upper bound, stated before the switch was built.** *Oracle:* on 7 of the 8
wrong rows some camera's own reading held the thrown cell, so a chooser that always knew
which camera to believe gains 7 rows (4 darts). No rule here is that chooser: 55 of the 139
right rows also carry a camera whose own reading is wrong. *Reach:* a fused solve has a
constraint today's solve lacks on 3 wrong rows (the T2+ ones) and on 40 right ones (L2+T,
L1+T, T2+); on those 3 the tips are 11-36 mm apart, which is not two readings of one point.
On the 4 wrong L3 rows the cameras that read the dart right already have their lines in the
solve. **So the bound on the fixtures for a tip entering where a camera has no line is 0 to
1 dart**, with 40 standing rows exposed.

The placed tips themselves, against the solved entry (on the board, r <= 170 mm): from
cameras that gave a line, n=255, median 6.9 mm, p90 11.7, 239 within 15 mm; from cameras
that gave none, n=20, median 8.8, 18 within 15 and the other two 183-186 mm off. Of the 407 tips
placed over all windows of the six replays, 78 sit beyond the doubles' wire (r 171-297):
the flight's end or the surround, not a tip in the board.

**The census, live** (`--live LOG TRUTH ...`, the eight device/2 days in `sessions/`,
2026-10-13..23; 10-19 joins nothing, every row is DROPPED). A shipped log carries **no
camera's own reading** (`I1628LONE` and `I1512CAM` are behind the census pin), so the
oracle bound **cannot be computed live**. What the log does carry is each camera's axis
refusal, so the evidence class can be recovered, with "placed a tip" taken as "its refusal
is not rim-only" (#1689). 4,430 COUNTED darts joined; 105 corrected to a sector (removed
darts and Casual turn totals, 122, are no misreading).

| path | class | standing | corrected | corrected to a cell the board offered |
|---|---|---|---|---|
| geometry | L3 | 1,473 | 27 | 27 |
| geometry | L2+T | 1,553 | 29 | 29 |
| geometry | L2 | 102 | 7 | 7 |
| vote | L1+T | 452 | 25 | 22 |
| vote | L1 | 221 | 4 | 2 |
| vote | T2+ | 131 | 6 | 4 |
| vote | T1 | 247 | 7 | 2 |
| vote | none | 24 | 0 | 0 |

**The live bound: 60 of the 105 corrections are in a class the fused solve can reach, 55 of
them one wire away (corrected to the alternative or a candidate), beside 2,136 standing
darts in the same classes.** It is a bound on where the switch can act, not on what it
gains: whether the tip that would enter held the right cell is not in any log. "Standing"
is not "right" outside a day's marked span. The truth lines' `cameras` column reads 28
three-camera solves of 52 on 2026-10-20, not the 18 of 84 the issue's brief carried; that
figure was not reproduced.

**What the switch does.** `OD_FUSE=on` (unset: today's solve, no tip ever a constraint).
In `entry_intersection::solveEntry` the lines are weighted as they always were (each by its
perpendicular sigma at the entry: the lateral floor, the direction floor over the lever,
#1911's scale). Then:

- *The lines crossed.* A camera that gave the crossing no line (refused axis, or excluded as
  the liar) enters with its placed tip as a point constraint of **7.5 mm** a side (the 8.8 mm
  median above over 1.177), if the tip is on the board (r <= 170 mm) and within 15 mm
  (`tipAgreeMm`, the corroboration distance the solve already had) of the lines' own entry.
  A tip farther off is refused by name and the lines' entry stands unmoved.
- *One line, or lines that will not cross.* Another camera's tip within 15 mm of the line
  gives an entry (several tips must also lie within 15 mm of each other).
- *No line.* Two or more tips within 15 mm of each other give an entry at their weighted
  mean. **One tip alone gives none**: it is one camera's reading and the vote publishes it,
  flagged, as today.

The covariance, the redundancy (#1681), the across-wire sigma and the flag all come from
that one solve; a two-line solve with a tip in it no longer reads redundancy 0. The story:
a `FUSED:` line under the switch names every constraint and its weight (`FUSED: cam 1 line
sigma 6.2 mm, cam 3 line sigma 3.5 mm; cam 2 tip sigma 7.5 mm (4.1 mm from the entry); the
tip(s) moved the lines' entry 3.2 mm`), or the refusal; `UNCERTAINTY`'s provenance reads `a
fused solve: 2 line(s) and 1 camera tip(s) as point constraints`; `PATH` and `LINES` keep
their words (`LINES` still counts lines), and `cameras_used` in the pushed body gains the
cameras whose tips entered. `I1994FUSE` is the census line. `OD_FUSE=all` also lets a
camera that gave a line give its tip to a crossing; it was run on the kept windows only.

**The bakeoff** (`OD_WINDOW_UNIT=cycles OD_SPIKE_THRESHOLD=0.006 OD_LONE_CAMERA=on
testers/i1555_run.sh`, one binary, seven replays each, runs-wt-1994/bake-unset and
bake-on, 899 s and 850 s wall at load 1.1-1.3). **Unset is the baseline line for line**:
against `runs-wt-1997/bake-unset/1555` all seven replay logs (6,508 lines), the seven
censuses and both pooled files differ in nothing but `Processing: <ms>` and the
`CAPANCHOR` host clock, and no `FUSED` or `I1994FUSE` line is printed.

| | unset | `OD_FUSE=on` |
|---|---|---|
| pooled | 143..149/158 | 142..148/158 |
| r18+r22 | 82/86 | 82/86 |
| rig-20260918 | 38/40 | 38/40 |
| rig-20260922 | 44/46 | 44/46 |
| rig-20260929 | 61..67/72 | 60..66/72 |
| phantoms (r18+r22) | 2 (0 scoring) | 2 (0 scoring), the same unclaimed lines |

**One dart changed its score, right to wrong; none wrong to right.** Over the six graded
replays the switch asked 151 solves: 96 were the lines alone, 18 had a tip enter a
crossing, 16 were an entry where the lines alone refused, 21 stayed refused (the three
wrong T2+ rows among them: their tips sit past 15 mm apart, as the census said). Every row
whose published line changed:

| row | thrown | unset | on | which constraint |
|---|---|---|---|---|
| r29-opening v9.3 | T19 | **T19** vote (cam 2's lone reading), 0.7 | **S19** geometry, WIRE-UNCERTAIN, flagged with T19, 0.7 | cam 2's line + cam 3's tip (7.1 mm from the entry; cam 3 not straight at 2.63 px against 2.5); the entry is 1.4 mm outside the treble's outer wire. It is the dart the dev window's two-line solve already publishes S19 |
| r18 v2.3, both windows | S5 | S5 geometry, WIRE-UNCERTAIN (ring wire 3.1 / 5.4 mm), 0.7 / 0.9 | S5 geometry, SOLVED, 0.9 | cam 2's tip beside lines 1 and 3 moved the entry 3.2 / 2.7 mm outward, to 6.1 / 7.7 mm from the wire |
| r29 v5.3, both windows | S3 | S3 geometry, WIRE-UNCERTAIN, 0.7 | S3 geometry, WIRE-UNCERTAIN, 0.9 | cam 3's tip beside lines 1 and 2 moved the entry 5.5 / 5.9 mm |
| r18 v6.3, both windows | S2 | S2 vote, 0.7 | S2 geometry, WIRE-UNCERTAIN, 0.9 | cam 2's line + cam 3's tip (1.7 / 1.5 mm from the entry) |
| r18 v7.2, both windows | S20 | S20 vote, 0.9 | S20 geometry, SOLVED, 0.9 | cam 1's line + cam 2's tip (4.3 / 4.6 mm) |
| r18-opening v7.1 | S5 | S5 vote, 0.9 | S5 geometry, WIRE-UNCERTAIN, 0.7 | cam 1's line + cam 2's tip (3.7 mm) |
| r22 v3.2, both windows | D20 | D20 vote, 0.7 | D20 geometry, WIRE-UNCERTAIN, 0.7 | cam 3's line + cam 2's tip (3.2 / 3.0 mm) |
| r22 v5.3, both windows | S7 | S7 vote, 0.9 | S7 geometry, WIRE-UNCERTAIN, 0.7 | cam 3's line + the tips of cams 1 and 2 |
| r29 v2.2, both windows | T14 | T14 vote, 0.7 | T14 geometry, WIRE-UNCERTAIN, 0.7 | cam 3's line + cam 1's tip; cam 2's tip refused, off the board at r 219 |
| r29 v2.3, both windows | T11 | T11 vote, 0.7 | T11 geometry, WIRE-UNCERTAIN, 0.7 | cam 3's line + cam 1's tip; cam 2's tip refused, 50 mm off the line |
| r29 v7.3, both windows | S12 | S12 vote, 0.7 | S12 geometry, SOLVED, 0.9 | cam 1's line + cam 2's tip (2.0 mm) |

(The pin replay changes three rows' solver outcome and no published field.) Fifteen rows
moved from the vote to a solved entry with the same score, and the sixteenth is the loss.
The other 14 crossings a tip entered changed no published field. So on the fixtures the
switch buys **a position and a sigma of its own for 15 darts the vote published with neither, and
no score** -- and it costs one: where a lone reading was right and the second camera's tip
was 7 mm out, the fused entry follows the pair across a ring wire. r22 v3.2 and r29 v2.3 are
the two darts `OD_VOTE_WEIGHT=fit` broke (#1908); here both keep their score.

**The kept windows** (`opendartboard --replay-windows runs-wt-1995/1995/windows`, the 20
rig-20260918 darts, under five seconds a pass): unset, `on` and `all` publish the same 20
sectors. `on` moves three darts (one tip into a crossing, 3.2 mm; two vote darts to a
solved entry). `all` moves 15 of the 20 by up to 2.7 mm of radius and changes no sector --
v5.1 stays T15 (radius 0.5665 to 0.5667). **No live kept window exists** (#1991's corpus
is still unmade), so the switch has been graded on fixtures alone, and **the fixture rows do
not decide the default**: 147 rows hold one dart of difference, and the live classes the
switch reaches (L2+T and L1+T, 54 corrections beside 2,005 standing) are the ones no
fixture row can speak for.

**The default stays off**; it is the maintainer's call. What the measurement says: no score
gained anywhere, one lost, and 15 vote publishes given a position and a sigma.

**Tested** by `1994-fuse` (`testers/i1994_check.sh`, 98 s): 29 assertions on planted boards
-- the third camera's tip entering a two-line solve and pulling it 1.29 mm of the 6 between
them, 4.65 mm when claimed at 2.0 mm; the redundancy going 0.00 to 0.19; a tip 30 mm off,
or at r 285, refused by name with the entry unmoved; one line and a tip, and two tips 8 mm
apart, giving an entry; two tips 30 mm apart, one tip alone, and a camera's line with its
own tip giving none; off answering today's solve and today's refusal word for word -- then
three mutations of a scratch copy of `entry_intersection.hpp`, each predicted before it was
run, **all three held on the first run**:

- *weights ignored* (a tip's weight 1 whatever its sigma). Predicted 3 red, `weight:` 3. Held.
- *the tip constraint dropped* (no tip reaches the normal equations). Predicted 9 red:
  `enter:` 1, `weight:` 2, `check:` 2, `all:` 1, `oneline:` 1, `tips:` 2. Held.
- *the default moved* (`fuseTips = true`). Predicted 9 red: `unset:` 4, `enter:` 1,
  `check:` 2, `floor:` 2. Held.

Then `i1994_census.py --self-test` (11 checks).

**The gate, on this tree** (2026-11-14, `OD_SKIP_BUILD=1 testers/run_all.sh` by full label):
`1995-replay` PASS 367 s, `1510-fitcensus` PASS 245 s, `1512-intersect` PASS 22 s,
`1450-seal` PASS 10 s, `1994-fuse` PASS 87 s; `testers/census.sh` passes.

**Not run, not measured.** `OD_FUSE=all` through the bakeoff (the budget was two runs). The
switch beside `OD_SOLVE_CONTROL`, `OD_SISAL_MM`, `OD_STRAIGHT_PX`, `OD_SHAFT_ONLY` or
`OD_RING_REFIT`. A live board, a kept live window, the grader on a marked day. The Turnaus
side of a pushed body whose `cameras_used` names a camera that gave a tip and no line, or of
a geometry publish from one line. The 7.5 mm and the 15 mm were read off the same fixtures
the switch was then graded on. The whole `run_all.sh`, and the hand-linked testers other
than `1510-fitcensus`. The live census infers "placed a tip" from the refusal's words; it
was not checked against a log that carries `I1512CAM`. The binary the bakeoff ran differs
from the pushed tree by one comment line in `entry_intersection.hpp`.

## Not-straight silhouettes (turnaus#1993): the census of shadows that agree in the board plane and of neighbours in the visit, before any switch

**What was already there, read before anything was counted.** The issue calls both mechanisms
untried. The second is not: `OD_AXIS_STACK` (turnaus#1684, branch `issue-stacked-axis` at
4ea4474, never merged) subtracted the standing figures of the visit's earlier darts from a
refused figure and fitted again. It fired 1 / 9 / 10 times on r18 / r22 / r29, adopted
0 / 1 / 4, recovered one camera of three on its target dart (r29 v10.3), and its only changed
score was a loss (r29 opening v9.3, T19 to S19). Its finding was that a landing dart knocks
the standing one, so the older dart is outlined a few pixels beside its own earlier figure.
And a shadow test exists already: #1554's, by intensity polarity, inside the axis fit
(`shadowPx`, `applied` on every `I1511AXIS` line).

**The live kept frames, measured:** `sessions/2026-10-15/frames` holds 123 pictures, 41 darts
by three cameras, each one settled picture (#1787's `frame_keep`). No reference picture and
no calibration is beside them, so no fresh change can be cut from them and nothing can be
carried to a board plane: count (a) cannot be made on any live dart today. The first live
windows that can answer it are #1991's `OD_KEEP_WINDOWS`, and none has been collected.

**The two counts, and what each is.** Over the six graded replays of the bakeoff (the pin
left out), every camera-window refused `not-straight`:

- (a) *the shadow signature.* The camera's figure pixels and every other camera's fresh
  on-board change are carried to the board plane (each camera's own map and anchor, sequence
  space, millimetres). A figure pixel COINCIDES when another camera has fresh change within
  6 mm of it there. Two cameras' pictures of one dart cross at its tip and nowhere else (the
  lines cross at about 60 degrees), so every dart coincides near its entry: about 22 mm of
  each streak at this tolerance. The signature is therefore stated as: coincident pixels at
  least 10% of the figure AND spread over at least 40 mm of the board (the diagonal of their
  2nd-98th percentile box). The valid figures are counted the same way as the control.
- (b) *a neighbour.* An earlier dart of the same visit entered within 25 mm on the board
  (15 and 40 beside it); a dart's place is its solved entry, or the middle of the thrown
  cell where nothing solved.

**Predictions, written before either count** (2026-11-14):

1. (b) 35-45% of the not-straight refusals have a neighbour within 25 mm (#1684 counted 13
   of 32 within 30 px on the dev windows), and the first dart of a visit is refused less
   often per camera than the second and third.
2. (a) at most 15% of the not-straight refusals carry the signature, and the valid figures
   carry it at about the same rate -- that is, I expect the board plane NOT to separate a
   shadow from a dart at a 6 mm tolerance. If the refused figures carry it at three times
   the valid figures' rate or more, the prediction is wrong and the mechanism is supported.
3. Dropping the coincident pixels and fitting again passes the gate on at most 5 of the
   refusals pooled over the six replays.
4. #1554's intensity test already `applied` on fewer than 10% of the refused figures.

**The counts** (`testers/i1993_census.py --bakeoff`, on runs-wt-1994/bake-unset for (b) and
on this tree's `OD_PLANE_CENSUS=1` bakeoff for (a); 68 not-straight camera-windows on the six
graded replays, cameras 19 / 34 / 15, 46 of them on vote darts. A first count read 76: the
ordinal join of unannotated rig-20260929 names one window for two darts of an unplaced
visit, and the tester now counts a window once.)

| prediction | count | verdict |
|---|---|---|
| 1. 35-45% have an earlier dart of the visit within 25 mm | 14 of 68 (21%); 4 within 15 mm, 30 (44%) within 40 mm; 15 have no earlier dart placed | **wrong**, lower |
| 1. the first dart of a visit is refused less often | per fitted camera-window: 1st 14/135 (10.4%), 2nd 19/138 (13.8%), 3rd 35/134 (26.1%) | held |
| 2. at most 15% carry the shadow signature, the valid figures about as often | refused 0 of 68; valid 2 of 337 | held |
| 3. at most 5 second fits pass the gate | 56 fitted again, **1** passed | held |
| 4. #1554's polarity test `applied` on under 10% of the refused | 24 of 68 (35%) | **wrong** |

By replay, (b) within 15 / 25 / 40 mm: r18 dev and opening 0 / 0 / 0 of 4 each; r22 dev
2 / 3 / 7 of 11, opening 2 / 3 / 7 of 12; r29 dev 0 / 4 / 8 of 18, opening 0 / 4 / 8 of 19.
The places are coarse: 22 of the 68 sit on a solved entry, 46 on the published radius at the
middle angle of the thrown cell (up to half a wedge off, 16 mm at the treble), none on a
bare cell middle. The 25 mm figure is good to about one row either side; the ordinal trend
does not depend on it.

(a) in full. Median share of the figure that coincides at 6 mm: refused 2.0% (p90 5.9%),
valid 2.8% (p90 8.2%). Median span of the coincident pixels: refused 16.5 mm (p90 26.2),
valid 17.8 mm (p90 21.7). That is the dart's own entry and nothing more, on both: two
cameras' pictures of one dart cross at its tip, about 20 mm of each at this tolerance, and
the refused figures carry no more of it than the straight ones. On the 20 kept windows of
rig-20260918 the same count at 3, 6 and 10 mm: refused 0 / 0 / 0 of 4 with the signature,
valid 0 / 1 / 1 of 44; no second fit passed at any of the three.

The one second fit that passed is r29 dev v1.1 camera 2, 2.63 px to 2.44 px: 122 of 7,821
pixels dropped over 19.7 mm, which is the tip's own crossing. It is a figure 0.13 px over
the gate losing its last millimetres, not a shadow removed, and the same dart in the opening
window (2.57 px) did not pass.

**Live, what can be counted** (`i1993_census.py --live`, the PATH and LINES sentences, a
dart's place read from the SCORE lines between ENDs): darts with a not-straight camera, by
place in the visit --

| session | 1st | 2nd | 3rd |
|---|---|---|---|
| 2026-10-15 | 457 of 1,079 (42.4%) | 651 of 1,041 (62.5%) | 687 of 970 (70.8%) |
| 2026-10-17 | 66 of 231 (28.6%) | 107 of 220 (48.6%) | 121 of 203 (59.6%) |
| 2026-10-20 | 20 of 37 (54.1%) | 22 of 30 (73.3%) | 14 of 25 (56.0%) |

(2026-10-15: 483 + 769 + 922 = 2,174 camera refusals, #1911's figure.) A Casual visit that
ran past three darts counts its later darts as third.

**What the census says.**

- *Shadows that agree in the board plane: nothing to act on.* No refused figure on the
  fixtures carries one. This is not the tolerance being too wide to see it -- at 3 mm the
  answer is the same on the kept windows -- it is that the refused figures hold no second
  cluster of change on the board face at all. Whatever bends them stands off the board.
  The fixtures are one rig under one light; a live board's 42% of first darts refused
  (against the fixtures' 10%) is a different population, and it cannot be asked this
  question until kept windows (#1991) exist for it.
- *The visit's earlier darts: the effect is real and it is not nearness.* A third dart is
  refused two and a half times as often as a first on the fixtures and 1.7 times live, but
  only a fifth of the fixtures' refusals have an earlier dart within 25 mm. #1684's
  subtraction acts on overlap in the picture, and measured 0 / 1 / 4 adoptions. It was not
  built again here: the census gives it fewer targets than #1684 counted (13 of 32 within
  30 px), and its measured result stands.
- *#1554's polarity test applied on 24 of the 68* and they were refused all the same, so a
  third of the refusals already had their shadow-classified pixels taken out.

**`OD_PLANE_DROP=on`** (off unset) is the first mechanism as a switch, built with the census
because the census needed its second fit: a figure refused `not-straight` is fitted again
without its coincident pixels, every gate unchanged, and that fit is the camera's axis only
if it passes them all (`plane_agreement.hpp`; `score_processing::agreeInBoardPlane`, called
before the score on a live window and on a kept one). The tip and the vote are untouched.
`OD_PLANE_CENSUS=1` prints the `I1993 PLANE` line and adopts nothing; `OD_PLANE_TOL_MM`
moves the 6 mm. Unset, a window keeps none of the inputs and nothing is computed.

**The bakeoff** (`OD_WINDOW_UNIT=cycles OD_SPIKE_THRESHOLD=0.006 OD_LONE_CAMERA=on
testers/i1555_run.sh`, three runs, 860-868 s wall each at load 1-2; runs-wt-1993/bake-census,
bake-on, bake-unset). **Unset is the baseline line for line**: against
runs-wt-1994/bake-unset/1555 the seven replay logs, seven censuses and both pooled files
(7,443 lines) differ in the seven `END OF FOOTAGE` wall-clock lines and nothing else, and no
`I1993` line is printed. The census run differs from it by its own `I1993 PLANE` lines only.

| | unset | `OD_PLANE_DROP=on` |
|---|---|---|
| second fits made (r18 dev / opening / pin, r22 dev / opening, r29 dev / opening) | -- | 3 / 3 / 3, 10 / 11, 14 / 15 |
| adopted | -- | 0 / 0 / 0, 0 / 0, **1** / 0 |
| three-line solves, six graded replays (of 151 darts) | 79 | 80 |
| two-line solves / no entry | 35 / 37 | 34 / 37 |
| not-straight (cam 1 / 2 / 3), on vote darts | 19 / 34 / 15 = 68, 46 | 19 / 33 / 15 = 67, 46 |
| not-a-shaft / rim-only / no-figure | 4 / 45 / 1 | 4 / 45 / 1 |
| r18+r22 | 82/86, 2 phantoms (0 scoring) | 82/86, 2 phantoms (0 scoring) |
| pooled | 143..149/158 | 143..149/158 |

The one changed dart: r29 dev v1.1 (thrown S5, window 1). Off: S5 from cameras 1 and 3,
entry (68.4, -18.4) mm, 3.67 mm from the wedge wire, published at confidence 0.9. On: S5
from three lines, entry (69.0, -21.0) mm, 1.35 mm from the wire, published at 0.7. Same
score; the third line moved the entry 2.7 mm toward the 5/20 wire and the flag lowered the
confidence. No other row of any replay moved, and no vote dart gained a line.

**Verdict.** Negative. The switch does on the fixtures what the census said it would: one
adoption in 59 second fits, and that one is the gate's margin. Default off; there is no
case here for turning it on, and a fair case for removing the adoption and keeping only the
census line for the first live kept windows.

**Tested** by `1993-plane` (`testers/i1993_check.sh`): 25 assertions on points planted in
the board plane, then five mutations of a scratch copy of `plane_agreement.hpp`, each
predicted before it was run. On the first run one assertion was red ON THE TREE (`tol:` asked
that a line 4 mm from its twin not coincide at 2 mm; a 1 mm raster rounds both, so it does),
which put one extra red in three of the five mutations; with the assertion asking 1 mm all
five hold: *self-compared* 9 (`cross:` 3, `shadow:` 1, `tol:` 1, `self:` 2, `fit:` 2),
*tolerance-ignored* 1 (`tol:`), *default-moved* 1 (`unset:`), *gates-ignored* 1 (`adopt:`),
*any-refusal* 2 (`retry:`). Then `i1993_census.py --self-test` (12 checks).

**Not done, not measured.** The issue's third bullet (#1910's extra settled frames tried
only where the average was refused: #1910 is unmerged and was not brought in) and its fourth
(`OD_SHAFT_ONLY` and `OD_UNDISTORT` beside these on a replay corpus: none exists). The
subtraction of earlier darts' figures (above). Count (a) on any live dart. `OD_PLANE_DROP`
at a tolerance other than 6 mm through the bakeoff, or beside any other switch. The whole
`run_all.sh`. The 10% and 40 mm of the signature were set from the geometry before the
count and never tuned; a shadow shorter than 40 mm on the board would not be called one,
but the shares (2% against 2.8%) say the same thing without the threshold.

**The gate, on this tree** (2026-11-14, `OD_SKIP_BUILD=1 testers/run_all.sh` by full label,
one at a time after the bakeoffs): `1993-plane` PASS 108 s, `1512-intersect` PASS 32 s,
`1450-seal` PASS 11 s, `1994-fuse` PASS 97 s, `1510-fitcensus` PASS 258 s, `1995-replay`
PASS 320 s; `testers/census.sh` passes. The binary the three bakeoffs and the gate ran is
the one built at d11eb50; the commits after it touch `testers/i1993_census.py`, the check's
one assertion and this file.

## A board whose black beds key red (turnaus#2003): a second reading at the ring, `OD_RED_KEY`, default

**The fault.** On 2026-11-17 at 21:09 the club's board, a Harrows since late October,
refused camera 1 on the averaged frame (`the doubles ring could not be fitted ... 120 rays
traced, 33 gave a boundary point`) and on all 31 further looks (`the fitted conic is 29 px
and this board's radius by its ring identity is 311 px`, two wire candidates, R=0), and set
it aside. Cameras 2 and 3 were sealed. Two afternoon starts the same day sealed camera 1 on
11 and 5 of 12 looks.

**Reproduced off a still.** The board's own `cache/backgrounds/` of that start
(`testers/fixtures2003/`) through `geometry_calibration::calibrateSingleCamera`
(`testers/i2003_still_census.cpp`), on main f954238:

| camera | sees | bull | span | ring identity | traced doubles | wire candidates | R |
|---|---|---|---|---|---|---|---|
| 1 | no | (698,297) | 312 px | doubles | 39 px | 2 | 0 |
| 2 | yes | (652,229) | 339 px | doubles | 334 px | 61 | 0.657 |
| 3 | yes | (656,300) | 202 px | trebles | 333 px | 54 | 0.868 |

Camera 1's row is the log's look for look: a board of 311..312 px, a conic of 28..29 px
there and 39 px here, two candidates, R=0. The still is a thirty-frame mean through a JPEG
and a look is one frame. Camera 2's twelve live looks read R=0.601..0.961 with the bull
anywhere in (644..652,223..232), and its still reads 0.657 at (652,229): inside that, at
the low end. Camera 3's read 0.833..0.895 at (656,299..300), and its still 0.868.

**The first stage that is wrong is the colour key, and the bull is right.** The bull is
found at (698,297) by the nested green-and-red rule, where the afternoon's sealed looks put
it. (The averaged frame's (673,359) is a different picture, taken two seconds after the
cameras opened, and there is no copy of it.) What is wrong is the mask the ring is traced
through. Of the pixels the key called red:

| camera | keyed red | value 40..79 | the ring itself |
|---|---|---|---|
| 1 | 49,112 px | 19,983 (41%) | value 228..254, saturation 124..142, at four points |
| 2 | 35,127 px | 7,240 (21%) | |
| 3 | 26,740 px | 1,314 (5%) | |

Those are black beds. One of camera 1's reads B,G,R = 52,52,66: hue 0, value 65, a
saturation of 47 on a chroma of 14, under a red floor the frame's ramp has lowered to 40
at that row (200). HSV saturation is chroma over value, so a nearly black pixel with a faint
warm cast clears the floor on almost no colour. On camera 1 -- the flattest view, and the
one the lamp is behind -- they run along the beds from the bull through the trebles to the
doubles, so the doubles mask is one region of 83,941 px where it should be a ring, the rays
from the bull meet "a ring" at the first bed, and the doubles ellipse is fitted at 42x78 px. The
cream beds do not key (saturation 12..18). The Harrows' red and green are not the fault.

**The change.** A camera refused *at the ring* is read a second time, on the same picture,
with the dark red set aside (`color_processing::ColorParams::darkRedSetAside`): every
red-keyed pixel whose chroma (max minus min of B, G, R) is under Otsu's cut over the
red-keyed pixels is not red for that reading. The cut reads 69, 68 and 61 on the three
stills, between a dark mode at 10..39 and the ring's at 60..150. If the second reading
calibrates it is the camera's, and one INFO line says so with both counts and the cut; if
it does not, its lines are dropped (`logging::Held`) and the first refusal stands word for
word. "At the ring" is two exits and nothing wider: the doubles ring could not be fitted,
or the ring that was traced reaches under half the span of the colour it was traced through
(the span is the doubles or the treble ring, so a real one reads 0.98..1.65 of it).

`OD_RED_KEY=first` is one reading as keyed, the detector before this. `OD_RED_KEY=always`
sets the dark red aside on the first reading; it has **not** been run on the Winmau
fixtures and is there to measure with.

**On the stills.**

| camera | `first` (main) | unset | `always` |
|---|---|---|---|
| 1 | refused, R=0 | **R=0.882**, bull (698,298), 2.6 mm fitted / 4.4 mm held out, read twice | R=0.882 |
| 2 | R=0.657, bull (652,229), 3.3 / 6.8 mm | the same row, read once | R=0.906, bull (646,228), 2.3 / 3.5 mm |
| 3 | R=0.868, bull (656,300), 2.7 / 4.0 mm | the same row, read once | R=0.862, bull (656,300), 2.0 / 3.8 mm |

Camera 1 calibrates at any fixed chroma cut tried from 20 to 90 (R 0.868..0.924), so the
result does not hang on where Otsu lands. Camera 2 is the one to watch: two of its twelve
live looks passed at R=0.607 and 0.601 against a gate of 0.6, with the bull 4..6 px from
where its best looks put it, and under `always` its still reads 0.906 at the best looks'
bull. A camera 2 look that falls under the gate is refused on coherence, which is not one
of the ring's exits, and gets no second reading. That is a reason to measure `always` on
the fixtures; it is not a result.

**Why it is the default, and what that rests on.** The first reading is the old function
body, unchanged, and its answer is returned untouched whenever it is a board; so a camera
that calibrates is measured as it was. A refused look that a second reading rescued would
change which look is sealed (#1456), and the Winmau fixtures do have refused readings --
clipped by the frame, and wire coherence 0.578 and 0.318 against 0.6 -- which is why the
second reading is given to the ring's two exits only. Neither occurs on the fixtures.

**The bakeoff** (`OD_SKIP_BUILD=1 testers/run_all.sh 1555-bakeoff`, 2026-11-17 23:46, the
binary built at b8b032a, 937 s wall at 83% host busy, load 3.7 at the start and 9.5 at the
end, the tester's own `rc=0`), against the #1993 gate's unset run of 2026-11-14 on this box
(`runs-wt-1993/1555/`, the tree main f954238 merged):

| | main (2026-11-14) | this branch |
|---|---|---|
| POOLED-r18+r22 | 82/86 | 82/86 |
| POOLED, six runs | 143..149/158 | 143..149/158 |
| `I1555 ACCURACY`, `I1555 POOLED`, `I1536`, `I1657` lines of `out.txt` | 646 lines | the same 646, no line differing |
| `SCORE:` lines, seven replays | 26, 26, 26, 28, 30, 46, 46 | the same, no line differing |
| calibration lines (the ring, wire, mask, orientation and LOOK AGAIN lines), seven replays | 24, 24, 24, 160, 60, 28, 100 | the same, no line differing |
| second readings taken | | 0 in all seven |

Timestamps and `Processing: N ms` stripped before comparing, nothing else. Each replay's
log is one line shorter here: the 2026-11-14 run had `OD_SPIKE_THRESHOLD=0.006` in its
environment, which is the default value and prints one WARN. The pin was not run through
the bakeoff: with no second reading taken, unset and `first` are the same run.

**Tested** by `2003-harrows` (`testers/i2003_run.sh`), which compiles the calibration from
source and reads the three stills three ways on one binary. Under the pin camera 1 is
refused, and at the ring (39.4 px traced on a span of 311.6): that is the control, and a
camera 1 that calibrated as keyed would mean the pictures no longer hold the fault. Unset
it calibrates with its bull within 5 px of (698,297) and the log says once that it was read
a second time; cameras 2 and 3 are the pin's rows byte for byte and are read once. A fourth
picture is made for the path no camera gave: camera 1's still with everything but the
middle of the board painted black is refused at the ring by both readings (37 of 120 rays),
and its log unset is the pin's line for line at DEBUG, one refusal -- a second reading that
does not calibrate says nothing.

The same harness on main f954238's `src/` (`testers/i2003_run.sh <tree>`, the fix taken out
whole) is red, rc=1, and names the camera:

```
FAIL camera 1 did not calibrate on the club's Harrows board: sees=0 whole=0 trusted=0 geometryAccepted=0 R=0.000000 conic=39.4 span=311.6
FAIL said the log names a second reading of camera 1 0 time(s), not once
FAIL always camera 1 did not calibrate with the dark red set aside from the start: sees=0 R=0.000000
```

Two things were tried by hand on the way to that fourth picture and are worth knowing.
With camera 1's doubles ring painted out, whole or over 250 degrees of it, the second
reading *calibrates* -- on the treble ring (R=0.73 and 0.72, a conic of 183 px), with the
board model then rejected (`geometryAccepted=0`, 6.6 and 67.9 mm). The first reading
refuses both pictures. A doubles ring that does not key at all is not what the club's
pictures show, and a rejected model keeps a camera out of the geometric solve; but it is a
board the second reading seals a camera on and the first does not, and it was found, not
looked for.

**The gate, on this tree** (2026-11-17/18, `OD_SKIP_BUILD=1 testers/run_all.sh` by label,
one at a time, another session's work on the box throughout, load 6..10): `1555-bakeoff`
the tester's own `rc=0` in 937 s (above; run_all's verdict line for it was lost, because
`run_all.sh` was edited while it ran), `2003-harrows` PASS 280 s, `census` PASS 17 s,
`1733-rescued` PASS 233 s, `bull-colour` PASS 111 s, `1605-looks` PASS 474 s,
`1456-bestlook` PASS 376 s. The binary the bakeoff, `1733-rescued` and `bull-colour` measured was built at
b8b032a; `1605-looks` and `1456-bestlook` refuse a binary older than its source and ran
on a rebuild at 0d36efb, whose `src/` differs from b8b032a's in comments only. Not run:
the rest of `run_all.sh` (171 testers), any Windows build (`logging::heldLines` is an
`inline thread_local`, new to this tree), and `OD_RED_KEY=always` on any Winmau fixture.

**Not done, not known.**
- One still per camera, one evening. The averaged frame that failed first (bull (673,359),
  33 of 120 rays) and the frames of the 31 looks were not kept; the second reading is
  argued for them from the log's numbers, not run on them.
- Why the afternoon passes and the evening does not is consistent with this (a lamp behind
  camera 1 lifts black beds over the value floor) and is not shown: there is no afternoon
  picture in colour.
- Camera 2 (above). A camera that calibrates is not read twice and a coherence refusal is
  not the ring's, so the default leaves it a hair over the gate on its worst looks.
- Darts. No footage of a dart on this board exists, so nothing here says the Harrows
  scores: its wire, its bed widths and its number ring are not the Blade 6's, and
  `BOARD RECOGNITION` still says Winmau.
- Wanted from the board: `--debug` logs or kept frames of one evening start and one
  afternoon start (the averaged frame and a few looks per camera, in colour), and a short
  recording with darts.


## A board waits for its cameras to settle before it calibrates (turnaus#2092), `OD_SETTLE_MS`, default

**What the club's log shows.** `harrows-20261117/board.log` holds three starts. On two of
them (18:25:33 and 21:09:41) all three cameras were refused on the averaged frame and every
camera but one passed on #1445's first further look:

| start | camera 1 | camera 2 | camera 3 | first look |
|---|---|---|---|---|
| 18:25:33 | doubles ring not fitted, 44 of 120 rays | ring within 0 px of the frame edge | 72.1% of the whole picture keys red or green | 1, 2, 3 all pass (R 0.93, 0.96, 0.83) |
| 21:09:41 | doubles ring not fitted, 33 of 120 rays | ring within 0 px of the frame edge | 75.5% of the whole picture keys red or green | 2 and 3 pass (R 0.91, 0.87); camera 1 refused on all 31, #2003's fault |

The averaged picture is `readAveraged(30)`, and it started the instant the third camera
opened: `Camera/video 3 initialized successfully` and `Capturing frames for calibration...`
carry the same millisecond. Its first frame arrived about 0.4 s after that (`CAPANCHOR`) and
the thirtieth about 2.2 s after (`Performing immediate calibration`). A camera's whole
picture keying as board colour is a colour cast over everything, which is what an automatic
white balance that has not converged looks like. **That is the likeliest reading and it is
not measured**: no start kept its frames. Nothing in the code points elsewhere -- there is
no retry loop in front of the average; #1445's looks are the retry, and on these two starts
they rescued five of the six refused cameras on their first look.

**The wait.** Between the cameras opening and `readAveraged(30)`, `scorer.cpp` reads frames
and watches each camera's mean blue, green and red (`src/utils/camera_settle.hpp`). A camera
has settled when, over its last 15 frames, each of the three means stayed within a band of 3
levels (of the 0..255 range) and the picture is not saturated (turnaus#2099, below). Brightness is all three moving together and white balance is one moving against the
others, so one test covers both. The wait ends when every camera has settled or when
`OD_SETTLE_MS` (default **10000**) has passed. One line per camera:

    SETTLE: camera 1 settled after 1834 ms and 56 frames -- the mean blue, green and red of its picture (91.2, 110.4 and 100.0 of 255) each stayed within a band of 3.0 levels over its last 15 frames and are not saturated, ...
    SETTLE: camera 2 hit the 10000 ms limit (OD_SETTLE_MS) after 10012 ms and 300 frames still changing -- over its last 15 frames one colour's mean moved by 7.4 of 255 ...

The 15 frames and the 3 levels are chosen, not measured on the rig. A camera that never
reads as steady -- a lamp beating against the frame rate, say -- costs the limit and is then
calibrated on as it is, which is the board before this change.

**No wait at all**, each said in its own `SETTLE:` line:

- `--reuse-calibration` with a cache file on disk. The start scores on what the last start
  measured. With the flag and no cache the board calibrates, so it waits.
- Any source that is a video file (`CaptureSource::isFile`). A recording has no exposure to
  settle, and reading it ahead would move the calibration window every replay is measured on
  (#1551). So no fixture, tester or bakeoff run waits, and none of their numbers can move.
- `OD_SETTLE_MS=0`, the board before this change. A value that is not a whole number of
  milliseconds is refused at WARN and the default stands.

`testers/i2092_check.sh` (`2092-settle`) holds the rule on synthetic pictures and a 33 ms
synthetic clock, with six mutations each red as predicted (no wait: 11 FAILs; band ignored:
6; colour blind: 1; limit ignored: 6; `--reuse-calibration` waits: 1; a dark camera spins: 1).
Since #2099 the tester holds the saturated cases too, so those counts are 20, 8, 1, 8, 1, 1,
plus #2099's two.
**Measured 2026-12-09 (1555-bakeoff, OD_WINDOW_UNIT=cycles):** a810322 82/86 r18+r22 and
143..149/158 pooled; this branch (#2092 and #2096 together) the same, and the 2,329 SCORE,
refusal, LOOK AGAIN, CAMERAS and GEOMETRY SEALED lines of the seven replays differ in nothing
but `Processing: N ms`, with all seven census files identical. Every replay logs
`SETTLE: not waiting ... a video file`. What it cannot show is that waiting fixes the club's starts. The next start's `SETTLE:` lines
are the first measurement: how long the rig's cameras take to settle, and whether the
averaged frame then passes.

### A saturated picture is not settled (turnaus#2099)

The club board's start of 2026-12-10 18:14 logged all three cameras `settled after 1247 ms and
15 frames -- ... each stayed within 3.0 of 255`. That line was read as a mean of 255, a white
picture. **It is not what the line said**: `3.0 of 255` was the band, `kSteadyBand`, and the
means were never printed, so whether those pictures were white is not known. 15 frames in
1247 ms is a camera steady from its first frame at about 12 fps.

What the line could not rule out is now ruled out by the rule. A picture whose mean blue,
green and red are **all** at or above 250, or all at or below 5, is a camera that has not set
its exposure: steady because there is nothing in it to move. Such a camera is not settled
however still it holds; the wait goes on until its picture is steady and not saturated, or
until `OD_SETTLE_MS`. It says so once, the first time:

    SETTLE: camera 1 is steady but saturated after 495 ms -- the mean blue, green and red of its picture are 255.0, 255.0 and 255.0, every one at or above 250.0, which is a camera that has not set its exposure yet; waiting for the saturated picture to clear (turnaus#2099)

and, if the limit comes first, `hit the 10000 ms limit (OD_SETTLE_MS) after ... still
saturated`, then calibrates on it as before. "Every colour" is deliberate: red alone at the
top is a colour cast, which the band already judges. The settled line now prints the means
it settled on. 250 and 5 are chosen, not measured. The timeout, `OD_SETTLE_MS=0`,
`--reuse-calibration` and video files are unchanged.

`2092-settle` gains a camera white (and one black) for 1.5 s then 120, which must settle at
1980 ms, a full window of its normal picture; one white for ever, which must hit the limit
and say it is still saturated; and a red-only 252 control. Two mutations: **saturation
ignored**, which is #2092's rule exactly, 8 FAILs (the white camera settles at 495 ms); **any
colour**, 1 FAIL (`cast:`).

## Why each camera failed, on the heartbeat (turnaus#2096)

Every beat now says how this start went: `start` (a ULID per run), `startRequest`,
`calibration`, and once calibration has finished `calibrationMs` and `calibrationFailures`.
`docs/api.md` has the body. The log says the same once per start:

    START 01JEX3T0Q8Z5K2V7N4M6B1C9D0 (turnaus#2096)
    CALIBRATION MEASURED: failed: camera 3 WIRES_UNCERTAIN -- the reason is the first refusal each camera recorded (turnaus#2096)

Each refusal in `geometry_calibration.cpp` records one sentence per camera
(`board_sight::recordCameraFault`, first wins), and
`src/detector/geometry/calibration/calibration_reason.hpp` reads the reason from that
sentence's opening words. The refusal paths are untouched:

| refusal recorded | reason |
|---|---|
| a camera that gave no frame (blank slot, `NoFrame`, or no frame on a cached start) | `NO_PICTURE` |
| `did not calibrate: there is no board in this frame` | `NO_BOARD` |
| `did not calibrate: it is not looking at the dartboard: N% of its whole picture...` (flood; `OD_LOOK=frame`'s single test) | `NO_BOARD` |
| `is not looking at the dartboard: N% of the circle its own board spans` (ring fitted, filled blob) | `NO_BOARD` |
| `... is not looking at a WHOLE dartboard` | `BOARD_CUT_OFF` |
| `did not calibrate: the bull could not be found` | `BULL_NOT_FOUND` |
| `did not calibrate: the doubles ring could not be fitted` (and board_look's `no doubles ring could be traced`) | `RING_NOT_FOUND` |
| `did not calibrate: the wire stage found N wire boundaries where a board has 20` / `N of the 20` | `WIRES_MISCOUNTED` |
| `did not calibrate: the wire stage could not place a board plane it trusts` | `WIRES_UNCERTAIN` |
| anything else, including a camera refused with nothing recorded (a cached slot that was refused at an earlier start) | `OTHER` |

On the club's log of 2026-11-17 the six averaged-frame refusals would read `RING_NOT_FOUND`,
`BOARD_CUT_OFF` and `NO_BOARD` per start -- and none of them would be sent, because each of
those cameras but the 21:09 camera 1 was then sealed by a further look. That camera would go
out as `RING_NOT_FOUND`, its first refusal, not the `WIRES_UNCERTAIN` its looks said.

## A camera the colour method refuses (turnaus#2093): the black-and-white fit, `OD_GREY_FIT`, default

**The finding.** The trial of 2026-12-09 (`~/opendartboard/grey-trial-20261209/`) made 81
pictures from nine stills (the club's three Harrows start-up pictures and six Winmau rig frames)
under nine simulated lights. The colour method placed the board on 30 of them, and on none of
the nine in warm light. A fit that uses only the black and white beds placed it on all 81.

**The change.** `grey_fit.hpp` is that fit. It finds the bull where the bed edges meet, then
fits a plane map of the board's beds to the grey picture by Nelder-Mead. The score is a
normalised correlation (1 = perfect), taken in five 72-degree sectors and averaged.
`grey_rescue.hpp` writes from the map what the colour path writes: the six ring ellipses (the
board's circles through the map), the bull to a fraction of a pixel, twenty wires (the
template's bed edges given to `wire_model`'s own twenty-fold fit on the plane through the
doubles ring), and the orientation. The orientation is `orientation_processing`'s own step,
run on the fitted geometry. It reads the printed numbers off the frame and never reads the
colour mask, so which bed is the 20 is decided the same way for both methods.

**Where it runs.** Once per camera, at the final refusal: in `lookAgainAtRefusedCameras`,
after the further looks are sealed, on each camera that every look refused, using its last
look (`geometry_calibration::rescueWithGreyFit`). The camera is the fit's only when the match
is at least `OD_GREY_FIT_MIN` (default 0.80). Otherwise the colour refusal stands, and one INFO
line says the fit was tried and what it matched. A rescued camera leaves `still_refused`, so
`faultAfterLooks` counts it as rescued, and its `cameraFaults` entry is erased. The CAMERAS
line adds `calibrated by the black-and-white fit: <n>` only when some camera is. A camera the
colour method or a look calibrates never reaches the call.

It does **not** run on the averaged frame. With the fit forced there, rig-20260922's cameras
were calibrated on the frame that holds visit 1's parked dart. No look was taken, the
background was not re-taken (#1605), and that run read 3 darts undetected and a scoring
phantom. It does not run under `OD_CALIBRATION_LOOKS=once`, on a source that offers no further
look, in the camera probe (`board_cameras.hpp`), or in the geometry review.

| setting | values |
|---|---|
| `OD_GREY_FIT` | unset / `on`: the backup above. `off`: no backup, the detector before #2093. `always`: the fit is every camera's method and colour is not read -- a measuring switch for the scoring check, not for a board |
| `OD_GREY_FIT_MIN` | the limit, a match in (0, 1); default 0.80. Anything else is ignored |

**The scoring check: the bakeoff with the fit forced** (`OD_GREY_FIT=always OD_SKIP_BUILD=1
testers/run_all.sh 1555-bakeoff`, 2026-12-09, the tester's own PASS, 26m45s at load 5-10). It
is set against main a810322's run on this box the same afternoon (`runs-wt-2092/1555/`,
742 s):

| | colour (main) | fit forced |
|---|---|---|
| POOLED-r18+r22 | 82/86 | **79/86** |
| POOLED, six runs | 143..149/158 | **135..139/158** |
| rig-20260918, two runs | 38/40 | 40/40 |
| rig-20260918, the `OD_SCORE_PATH=vote` pin | 17/20 | 16/20 |
| rig-20260922, two runs | 44/46 | 39/46 (3 undetected, 1 scoring phantom) |
| rig-20260929, two runs | 61..67/72 | 56..60/72 |

Every camera of every run calibrated by the fit, at a match of 0.893..0.967. Each camera's
orientation read the same wire for the 20 as the colour method did. rig-20260922 is not a
clean comparison: the fit calibrated it on the averaged frame and skipped the looks and the
background re-take that the colour run had (13 and 8 LOOK AGAIN lines). That is the failure
described above, not the fit's geometry. rig-20260929 has no looks in either run, so its
difference is the geometry, 5..7 darts. rig-20260918 is 2 better. **So the fit's geometry
scores within the bakeoff's spread on r18, and worse on r29.** Measured on one camera-still:
its doubles ring is 2.5% smaller in pixels than the colour trace's (354x593 against 363x608
on Harrows camera 1). After the colour path's de-bias (0.985 against the fit's 0.998), the
two differ by about 1.2%, which is about 2 mm at the doubles. Which of them is right is not
known.

**The rig fixtures at the default** (`OD_SKIP_BUILD=1 testers/run_all.sh 1555-bakeoff`,
OD_GREY_FIT unset, 2026-12-09, this branch's binary at 141e432, PASS in 12m35s) are main's:
POOLED-r18+r22 82/86, POOLED 143..149/158. The 646 `I1555 ACCURACY`, `I1555 POOLED`, `I1536`
and `I1657` lines of `out.txt` are identical to main's run. The `SCORE:` lines of all seven
replays (26, 26, 26, 28, 30, 46, 46) are identical too, with `Processing: N ms` stripped. No
line names the black-and-white fit: every camera the fixtures refuse on the averaged frame
seals a colour look, so the call is never reached.

**On the stills** (`testers/i2093_run.sh`, `2093-greyfit`, PASS in 12m56s at load 5-10). There
are nine stills: the club's three and the trial's six Winmau. Each is read as it is and under
warm, very warm and colourless light, one binary, with `OD_GREY_FIT=off` and unset. As they
are, all nine calibrate by colour, and the unset row is the pin's byte for byte, with no fit
run. Under the three lights the colour method refuses **27 of 27**, and the fit rescues
**27 of 27** at a match of 0.943..0.967. Each rescued camera is on colour's wedge 20 and within
6 px of colour's bull on the same still; most are within 3 px. Harrows camera 2 is held to
(646,228), where its best live looks put it (#2003 above). The fit reads (646,226) there, where
colour's still reads (652,229). A picture with the board painted out matched 0.281 and 0.238,
and a scrambled one 0.268 and 0.331; all four stay refused, and the log says what the fit matched.
The trial's other six lights were not run through the integrated path. The trial reads
0.943..0.968 on them.

The same harness on this tree with the default turned to `off`
(`testers/i2093_run.sh <copy>`, the fit taken out) is red, rc=1:

```
FAIL rescued harrows1 warm: sees=0 match=none bull (0,0) against colour's (698,298), wedge20=-1 against 7, geometryAccepted=0
FAIL rescued 0 of 27
FAIL noboard harrows1 noboard: sees=0, fit line absent, match none
```

**Time.** 8..14 s per camera on this PC in the trial (one process, -O2), 13.3 s in the check
under `--cpus=1`, and 34..70 s inside the bakeoff's container at host load 5-10. The fit is
single-threaded scalar float code: about 320 Nelder-Mead runs over about 5,700 samples each,
plus a vote over every edge pixel for about 9,600 bull candidates. A Raspberry Pi 4 runs that
kind of code roughly 4-6 times slower than this PC, so the **estimate is 50-80 s per refused
camera** on an idle Pi. That is not measured. Read the real figure from a board's log after
release, from the `in N s` of the line that says the fit was tried.

**Not done, not known.**
- The fit's geometry on darts at the club. No dart footage of the Harrows exists.
- Why r29 scores 5..7 darts worse with the fit. The rings come from the map and the board
  model's held-out residuals are then near zero by construction, so `geometryAccepted` says
  nothing about a fitted camera.
- The half-hidden board of the trial scored 0.60 with wrong rings, under the limit. Nothing
  between 0.60 and 0.84 has been seen, so the limit's margin on that side is one picture.

## Every colour calibration checked with the black-and-white fit (turnaus#2094), `OD_GREY_CHECK`, default

This collects the evidence #2095 needs. It changes nothing a board scores with.

**What it does.** After a start seals its geometry, each camera the colour method calibrated
is fitted again by the black-and-white fit (#2093) on the picture colour calibrated it from:
the averaged frame, or the look the camera sealed (#1456). One line per camera says how far
apart the two methods place the board:

```
GREY CHECK: camera 2, calibrated by colour, checked with the black-and-white fit on the same picture: bull 1.1 px apart (colour (626.0,292.0), fit (626.1,290.9)), doubles ring 6.7 px apart on average and 9.2 px at most (colour ..., fit ... px), match 0.967 against a limit of 0.800, in 27.5 s; the board scores with the colour calibration (turnaus#2094) [OD_GREY_CHECK=off]
```

The colour bull is the one the board plane is built through (`planeBullOf`). The doubles ring
is the outside of the doubles: the fit's ring is its map's image of the 170 mm circle at 72
points around the board, and each point is measured to the nearest point of the colour
method's stored `outerDoubleEllipse`. The line gives the mean and the largest of the 72.

**Where it runs, and why there.** On a thread of its own (`GeometryDetector::startGreyCheck`),
started at the end of `initialize`, after `GEOMETRY SEALED`. One camera at a time. The thread
lowers its own priority to nice 19 on Linux, or `THREAD_PRIORITY_IDLE` on Windows
(`src/utils/background_priority.hpp`). So start-up takes exactly as long as before, and the
READY beat is not delayed. Scoring never waits for the check. The thread is given copies of
the pictures, the bulls and the rings, so it cannot reach `calibrations`. A board that stops
first (the cycle budget, a signal, 06:00, a recalibration request) raises a stop flag in
`~GeometryDetector`. The fit reads the flag inside its bull vote and inside each Nelder-Mead
run, and the thread is joined. The log then names the cameras left unchecked:

```
GREY CHECK: the board stopped before camera(s) 2, 3 were checked; nothing is said about them (turnaus#2094)
```

It does not run on a cached start (`--reuse-calibration` looks at no board), under
`OD_GREY_FIT=always` (no camera is calibrated by colour), or on a camera the fit rescued
(#2093; that camera already has its fit line).

| setting | values |
|---|---|
| `OD_GREY_CHECK` | unset / `on`: the check. `off`: no check and no GREY CHECK line, the detector before #2094 |

**Measured** (`testers/run_all.sh 2094-greycheck`, 2026-12-09, the 4-core box at load 1-2,
`--cpus=2`, the dev build):

| | with the check | `OD_GREY_CHECK=off` |
|---|---|---|
| rig-20260918, the whole clip, wall | 47.1, 48.8 s | 46.6, 45.1 s |
| the same, median `Processing` of the SCORE lines | 57 ms | 56 ms |
| the same, SCORE lines | 26 | 26, identical byte for byte |
| a start that stops after one cycle, wall | 9.1 s | 10.3 s |

The fit took **27.5..29.6 s per camera**, so about 85 s for the three. It took the same time
while the replay loop ran flat out beside it (29.2..31.2 s for camera 1) as while the board
was idle, so on two cores the check and the loop do not compete. A start that stops straight
after its seal is no longer than under the pin: before the stop was read inside the fit's bull
vote it was 2-5 s longer (12.3..14.1 s against 9.2..10.7 s), all of it the wait for the vote
to end. Start-up itself is not touched: everything the check does happens after `GEOMETRY
SEALED`.

The three cameras on rig-20260918: bulls 0.7, 1.1 and 2.5 px apart, doubles rings 9.0, 6.7
and 8.9 px apart on average (12.0, 9.2, 12.8 at most), matches 0.965..0.967. The fit's
doubles ring is the smaller one on all three (camera 1: 379x611 against colour's 396x632).
That is the size difference #2093 measured on Harrows camera 1, now on a second board.

**The Raspberry Pi, scaled and not measured.** The detector is built with no
`CMAKE_BUILD_TYPE`, so with no optimisation. That is true of `make build` in `release.yml`
and of `run_all.sh`'s build alike, and the 27.5..29.6 s above is that build. #2093's estimate
of 50-80 s per camera started from 13.3 s measured at `-O2`, so it is for a build the board
does not run. Taking the same rough 4-6x for a Pi 4 against this PC, the check should take
**about 2-3 minutes per camera, and 6-9 minutes for a three-camera board**, on one core at
nice 19 after READY. The real figure is the `in N s` of each GREY CHECK line on a board's
log. A board restarted inside that window (06:00, a recalibration) leaves the remaining cameras
unchecked and says so.

**Red without the check.** The same tester on this tree with the call to `startGreyCheck()`
commented out, rebuilt, is red (rc=1). The control half stays green:

```
FAIL started the check named '' (0 start line(s)); the seal scores with '1 2 3'
FAIL checked camera 1: 0 line(s); colour bull '' against sealed '671.0,309.0', bull none px, ring none px, match none
FAIL checked camera 2: 0 line(s); ...
FAIL checked camera 3: 0 line(s); ...
OK   off OD_GREY_CHECK=off says nothing about a check, on the whole clip and on one cycle
OK   unchanged the check, off and held runs seal the same geometry
OK   unchanged both runs publish the same 26 SCORE lines
FAIL stopped: stop line absent, rc 0, -0.2 s longer than under the pin
I2094 FAIL (5)
```

**How the tester keeps a board up long enough.** A replay of rig-20260918 ends about 45 s
after its seal. Under `OD_REALTIME_REPLAY=on` it is no longer, and either way only camera 1
is checked before the board stops. So the run that holds all three lines (`held`) unplugs
every camera from read 40, after the calibration's 30, for 150 s. It uses #899's
`OD_BLIND_AFTER` and `OD_BLIND_FOR_MS`. It seals the same geometry as the plain run.

**Not done, not known.**
- Club nights. This is what they are for.
- Whether nice 19 is enough on a Pi 4 that is already short of time per cycle. The thread
  takes one core of four, and OpenCV's own worker threads (the fit's three blurs and its
  Sobel) run at normal priority for the milliseconds they take.

## The detector is built optimised (turnaus#2098)

Until #2098 nothing named a `CMAKE_BUILD_TYPE` for the Linux build -- not `make build`
(the Pi package in `release.yml`) and not `testers/run_all.sh` -- and with g++ an empty build
type is no `-O` at all. `CMakeLists.txt` now makes a build that names no type `Release`
(`-O3 -DNDEBUG` on g++), and every configure prints `opendartboard build type: ...` with the
flags, so `build.log` and the release log say what was compiled. The Windows build was
already `Release` through `scripts/build-windows.bat` and does not move. The 27.5..29.6 s per
camera in #2094's section above, and the Pi estimate drawn from it, are the `-O0` build.

Measured with `2094-greycheck` on this PC (container `--cpus=2`), rig-20260918, the same
tree before and after:

| | before (no build type) | after (Release) |
|---|---|---|
| black-and-white fit, cameras 1, 2, 3 | 30.1, 27.9, 27.9 s | 9.9, 9.1, 9.0 s |
| median `Processing`, with the check / under the pin | 57 / 56 ms | 49 / 49 ms |
| whole clip, wall, with the check / under the pin | 48.7 / 45.7 s | 46.2 / 44.9 s |

The check's findings (bull and ring distances, matches) and the 26 SCORE lines are the same.
`1555-bakeoff` is unchanged: 82/86 on r18+r22, 143..149/158 pooled. `2093-greyfit`,
`1605-looks`, `1456-bestlook`, `1733-rescued`, `1929-recalibrate`, `2092-settle`,
`2096-start` and `1372-cached` pass on the optimised build.

**The Pi, scaled again.** The fit now takes about 9-10 s per camera here, close to the 13.3 s
at `-O2` #2093 started from, so #2093's 50-80 s per camera on a Pi 4 is the estimate for the
build the board will run after this, not #2094's 2-3 minutes. Still not measured on a Pi.
