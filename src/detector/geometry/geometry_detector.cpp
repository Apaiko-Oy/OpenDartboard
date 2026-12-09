#include <iostream>
#include <algorithm>
#include <cstdlib>
#include <ctime>

#include "geometry_detector.hpp"
#include "camera_quorum.hpp"
#include "look_choice.hpp"
#include "calibration/board_look.hpp"
#include "calibration/board_model.hpp"
#include "calibration/ring_census.hpp"
#include "calibration/geometry_calibration.hpp"
#include "calibration/grey_check.hpp"
#include "calibration/grey_fit.hpp"
#include "calibration/wire_processing.hpp"
#include "detection/dart_processing.hpp"
#include "detection/score_processing.hpp"
#include "detection/window_replay.hpp"
#include "utils.hpp"
#include "utils/board_sight.hpp"
#include "utils/cycle_cost.hpp"
#include "utils/od_clock.hpp"
#include "calibration/geometry_agreement.hpp"
#include "calibration/board_recognition.hpp"
#include "calibration/number_anchor.hpp"
#include "calibration/calibration_reason.hpp"
#include "utils/start_report.hpp"
#include "utils/background_priority.hpp"

using namespace cv;
using namespace std;

// ---- #1445: the board looks more than once, and the two numbers that say how often ----
namespace
{
    // MEASURED, on both fixtures, by testers/phases1445/1445-looks.sh. See the table
    // below; the constants are set from it and the harness re-derives it on every run, so
    // a re-shot fixture or a moved constant fails here rather than in a pub. This is
    // #1388's shape and it is deliberately the same shape: a budget nobody measured is the
    // one thing this slice must not produce.
    //
    // WHAT A LOOK IS. One frame, read from the camera, calibrated with the same
    // `calibrateSingleCamera` the first pass used. NOT another thirty-frame average, and
    // the measurement is why rather than a preference -- see the table. The averaged frame
    // is not a better picture of the board, it is a picture of thirty pictures, and a
    // bright edge present in any of them survives the mean with a thirtieth of its
    // contrast while a wire boundary that moved between them is smeared. That is a reading
    // no single frame gave, and it is the reading this issue is about.
    //
    // WHAT WAS MEASURED, per clip: the run of CONSECUTIVE looks that do not read a whole
    // ring, which is how long a board looking repeatedly would go on being refused by a
    // camera that can be calibrated. It is the direct analogue of #1388's longest run of
    // consecutive disagreeing samples, and it answers the same question -- how long a
    // disturbance this budget has to outlast.
    //
    // MEASURED 2026-09-20 on the 4-core box at load 1.9-3.7, with the integration sweep
    // finished and nothing else running, by testers/phases1445/1445-looks.sh: the averaged
    // frame each camera really calibrates on -- composed the way readAveraged(30) composes
    // one, from the seek DEBUG_SEEK_VIDEO puts that camera's slot at -- and then eighty
    // consecutive single frames after it.
    //
    //                          averaged   single frames    longest run of consecutive
    //                             frame   reading twenty   refused looks, 5 cycles apart
    //     mocks/cam_1                20          55 of 80   2
    //     mocks/cam_2                20          55 of 80   3
    //     mocks/cam_3                20          72 of 80   1
    //     rig-20260918/cam_1         20          29 of 80   4
    //     rig-20260918/cam_2         20          80 of 80   0
    //     rig-20260918/cam_3         21 REFUSED  42 of 80   5   <-- the maximum
    //
    // THE FIRST ROW OF THAT LAST LINE IS THE WHOLE ISSUE, and it reproduces on a quiet box:
    // #1442's twenty-one was measured at load 12-15 and flagged as possibly a figure the
    // load produced. It is not. For a FILE source `read()` takes the next frame and no
    // clock is consulted, so readAveraged(30) over a mock is the mean of thirty consecutive
    // frames and which thirty is decided by the seek alone -- the number is arithmetic, and
    // it came back 21 at load 1.9. That camera then reads exactly twenty on 42 of the 80
    // single frames composing and following that average. The average really is the worse
    // picture.
    //
    // WHY FIVE CYCLES APART rather than adjacent. Adjacent frames are not independent
    // readings, and the measurement says so: at a spacing of one the longest run of
    // consecutive refused looks is 18 (mocks/cam_2), at three it is 7, at five it is 5 and
    // at ten it is 3. Five is where the run stops falling steeply, and spending twelve
    // looks on twelve adjacent frames would measure very little more than one look.
    //
    // WHY TWELVE. Five is the longest run any camera of either fixture produced at this
    // spacing, so twelve outlasts it 2.4 times over -- the same margin #1388 gave itself
    // (an 11-to-12 s span against a 6.00 s disturbance) and for the same reason: five is
    // the longest run seen in this footage, not the longest run there is. The whole budget
    // spans 12 x 5 = 60 frames, which is 2.0 s at the mocks' 30 fps and 4.0 s at the 15 fps
    // a rig is more likely to run at.
    //
    // ONE CAMERA OF SIX IS IN THE POPULATION, and that is worth saying rather than hiding:
    // the budget's maximum and the issue's subject are the same camera. The other five rows
    // are what stops it being a constant chosen for one clip -- rig/cam_1 reads nineteen on
    // half its frames and would have wanted four looks had its average been refused, which
    // is the second-longest run and is measured on a camera this retry never touches.
    //
    // THE COST OF BEING WRONG IS NOT SYMMETRIC, and the margin goes the same way #1388's
    // does. A look is one frame read and one calibration, and it is spent ONLY on a camera
    // that has already been refused -- a board whose cameras all calibrated on the
    // averaged frame does not read a single extra frame and does not reach this code. An
    // over-long budget therefore costs start-up seconds on a board that is already in
    // trouble; an over-short one sets a healthy camera aside for the evening, which is the
    // fault this issue was filed on.

    constexpr int kFurtherLooks = 12;

    // #1605: TWELVE IS OUTRUN BY A DART STANDING IN THE BOARD, so the longer budget below
    // is THE DEFAULT since #1631, and OD_LOOK_BUDGET=12 is the pin that restores #1445's
    // twelve. It was opt-in (OD_LOOK_BUDGET=1605, still accepted and meaning the default)
    // while admitting the camera it rescues made that run score WORSE; #1618, #1627 and
    // #1456 took that cost away (the account is at the end of this comment).
    //
    // THE CAUSE. rig-20260922 did not exist when the table above was taken. On it, in the
    // dev window, camera 1 is refused on the averaged frame and on all twelve looks, so it
    // is set aside for the whole clip. The fault is on the frames, not in any gate: visit
    // 1's second dart (the 16, v1.2) arrives at f64 and its barrel stands straight down
    // through camera 1's bull (annotated shaft x=652..654 from y=103 to y=364; the bull is
    // at (653,302)) until visit 1 is pulled at f203-241. A bull cut in two by a barrel is
    // two half-bulls, and the bull stage picks one: (640,302) or (667,302), 13-14 px either
    // side of the opening window's (653,302), at 0.072-0.078 of the board where a whole
    // bull is 0.093. Every stage after it is measured from that wrong centre -- the 25 ring
    // refused, R=0.577558 on the wire model, then the treble ring traced as the board.
    //
    // MEASURED 2026-09-25 by testers/i1605_run.sh (the look census of #1445, run on that
    // clip from its dev seek, one frame every five cycles; frame indices are 0-based):
    //
    //     rig-20260922/cam_1, dev window   averaged f90..f119      REFUSED
    //                                      looks 1-24, f124..f239  24 of 24 REFUSED
    //                                      looks 25-89, f244..f564 65 of 65 CALIBRATE
    //
    // So the longest run of refused looks on a camera whose average was refused is 24, and
    // twelve does not outlast it -- 1445-looks.sh's own phase B assertion, which that
    // fixture fails on this tree as it did before #1605. The dart stood from f64 until at
    // least f239, and a start whose averaged frame began the moment it arrived (f64..f93)
    // reads look k at f93+5k, which first reaches f244 at k = 31. So 31 outlasts the whole
    // of the only bull-blocking dart measured, from any moment in its stay that a board
    // could have been started: a margin of 31/24 = 1.3 on this start, much less than
    // twelve's 2.4, because the disturbance lasts as long as a player leaves a dart in the
    // board and no margin over one example bounds it.
    //
    // WHAT 31 BUYS, and why it was not the default until #1631. With it camera 1 calibrates on look 25
    // (f244) at R=0.918783, bull (654,301), every ring in its window -- the opening
    // window's figures (R=0.873343, bull (653,302)). [#1456: that was the FIRST look to
    // pass. Since #1456 the camera is looked at to 31 and seals the best of looks 25-31,
    // which is look 28 at R=0.948774, bull (654,300); OD_LOOK_SEAL=first gives look 25.
    // Measured on rig-20260922 dev: 12/23 under the opt-in against main's 11/23, and 20/23
    // with OD_SEEK_ALIGN=1618 against 19/23 -- v2.1 S12 gained in both, nothing lost.]
    // But testers/run_all.sh 1555 on the
    // same binary puts rig-20260922 dev at 11/23 correct where twelve reads 15/23: visit
    // 2 is now detected but published S9 S9 T9 for 12 T9 T8, and D20 (v3.2), S19 and S7
    // (v5.2, v5.3), S3 and T9 (v7.2, v7.3) -- all correct on two cameras -- are lost to
    // the three-camera state vote and to geometric entries read through camera 1. The
    // calibration is right; what the rest of the detector does with a third camera in
    // this window is not, and that is the next stage to measure, not this one's to hide.
    //
    // #1618 MEASURED IT, AND IT IS NEITHER THE VOTE'S THRESHOLDS NOR CAMERA 1'S EVIDENCE.
    // Camera 1's valid axes in that run sit a median 0.6 deg and 3.9 px from the hand
    // annotations (12 darts; the opening window's: 0.3 deg and 3.8 px over 14). The fault
    // is the dev replay: DEBUG_SEEK_VIDEO starts the three files at frames 90, 84 and 79,
    // so camera 1 sees each throw eleven frames before camera 3 does, and once camera 1
    // votes, a throw is called twice. With the files aligned after calibration
    // (OD_SEEK_ALIGN=1618; the per-dart account is at scorer.cpp's seekAlignIsOn) this
    // budget reads 19/23 on that run. Both stayed pins while two darts correct on main
    // (v7.2, v8.1) still regressed with them, and aligning alone costs rig-20260918 dev its
    // v5.1.
    //
    // #1631: BOTH ARE NOW THE DEFAULT. #1627 repaired v8.1 (a settle spike no longer
    // loses the visit-7 takeout's event), and #1456's best-look seal composes with this
    // budget, so the measured figure with both on is 68/84 (81.0%) against 65..66/84 with
    // both off (#1627's 1555 census). The known losses against the old default are
    // rig-22 dev v7.2 (a lone camera-1 reading past the 3/19 wire; #1628 found no safe
    // rule) and rig-18 dev v5.1 (the marginal dart already recorded as flipping between
    // windows). OD_LOOK_BUDGET=12 and OD_SEEK_ALIGN=off restore the old default.
    //
    // The cost of the longer budget is the one argued above. A camera that calibrated within
    // twelve looks spends exactly what it spent under the twelve-look pin -- since #1456 that is
    // all twelve, the selection window (look_choice.hpp) -- and looks past twelve are
    // spent only on a camera that passed on none of them, so rig-20260918 (every camera on
    // the averaged frame) and rig-20260922's opening (camera 2 passes from look 3) are
    // byte-identical either way.
    constexpr int kFurtherLooksPastAStandingDart = 31;

    // How many capture cycles pass between one look and the next. Consecutive frames are
    // not independent readings -- whatever the camera is reading that a board does not
    // have is usually still there a frame later -- so spending the budget on twelve
    // adjacent frames measures very little more than one. This is the spacing the census
    // below was taken at.
    constexpr int kFramesBetweenLooks = 5;

    /**
     * OD_CALIBRATION_LOOKS=once restores the board this slice was filed on: one averaged
     * frame per camera and nothing after it, which is what every commit before #1445 did.
     * So the population this issue is about can be counted twice on ONE binary and the
     * difference is this function and nothing else (#1340).
     *
     * Anything but that exact word is ignored, so a typo looks again rather than silently
     * reading in the behaviour the issue was filed on. There is deliberately no word for
     * the reverse: looking again is what this stage now IS, not a mode it is in.
     */
    bool theBoardLooksOnlyOnce()
    {
        static bool v = []
        {
            const char *e = std::getenv("OD_CALIBRATION_LOOKS");
            return e && std::string(e) == "once";
        }();
        return v;
    }

    /**
     * #1605/#1631: how many further looks a refused camera is given. The budget that
     * outlasts a dart standing in the board (kFurtherLooksPastAStandingDart) by default;
     * OD_LOOK_BUDGET=12 is the pin that restores #1445's twelve, the default before #1631.
     * OD_LOOK_BUDGET=1605, the old opt-in, is the default and is accepted as such. Anything
     * but the exact word "12" is ignored, so a typo keeps the default.
     */
    int furtherLookBudget()
    {
        static int v = []
        {
            const char *e = std::getenv("OD_LOOK_BUDGET");
            return (e && std::string(e) == "12") ? kFurtherLooks : kFurtherLooksPastAStandingDart;
        }();
        return v;
    }

    /**
     * #1456's falsifier: OD_LOOK_SEAL=first seals the first look that passes and stops
     * looking at that camera, as every build before #1456 did (look_choice.hpp). Anything
     * but that exact word is ignored, so a typo keeps the best-of-budget rule.
     */
    bool firstLookWins()
    {
        static bool v = []
        {
            const char *e = std::getenv("OD_LOOK_SEAL");
            return e && std::string(e) == "first";
        }();
        return v;
    }
}

void GeometryDetector::lookAgainAtRefusedCameras()
{
    // ADR-0080 §2, checked rather than asserted. `sealed_geometry` is taken at the end of
    // `initialize` and never written again, so a non-empty seal here means this board has
    // already decided what its geometry is -- and changing it afterwards is the adoption
    // #899 refused and #1388 built a refusal around. This branch can only be reached by
    // somebody moving the call, which is exactly the mistake worth making impossible.
    if (!sealed_geometry.empty())
    {
        log_error("LOOK AGAIN refused: this board has already sealed its geometry, and a "
                  "calibration taken now would be adopted mid-run (ADR-0080 §2)");
        return;
    }

    // Which cameras have an EMPTY slot, and which of those are worth another picture.
    //
    // A camera that produced no frame is not a camera that was looked at and refused, and
    // it is left alone here on #1338's distinction rather than by oversight. Nothing about
    // its aim or its lighting has been concluded, because nothing was seen; what is wrong
    // is a cable, a hub or the bandwidth it shares (#1319), and reading the same silence
    // twelve more times says nothing the first silence did not. #1372 wrote down that a
    // camera which comes back during the evening is #899's review's errand and not
    // `initialize`'s, and that is still true.
    vector<size_t> still_refused;
    for (size_t i = 0; i < calibrations.size(); i++)
    {
        if (calibrations[i].sees_board)
        {
            continue;
        }
        if (board_look::verdict(calibrations[i].look) == board_look::Refused::NoFrame)
        {
            continue;
        }
        still_refused.push_back(i);
    }
    if (still_refused.empty())
    {
        return;
    }

    if (theBoardLooksOnlyOnce())
    {
        log_warning("OD_CALIBRATION_LOOKS=once is set: the " + to_string((int)still_refused.size()) +
                    " camera(s) refused on this start's averaged frame are not looked at again, "
                    "as they were not before #1445");
        return;
    }
    if (!further_look)
    {
        // Nobody offered. A detector calibrating from a still, or from a test's fixture,
        // has no second picture to be handed and says so once rather than looking like a
        // budget that was spent.
        log_info("LOOK AGAIN: " + to_string((int)still_refused.size()) +
                 " camera(s) were refused on this start's averaged frame and nothing offered "
                 "this detector another look, so the first frame is the only evidence there is");
        return;
    }

    // #1457: A LOOK IS NOT AN ATTEMPT TO BE REPORTED, and there are two channels where
    // that has to be said. This one is the fault record; the other is the log, and it is
    // said at the call below with `RefusalIs::ARepeat`.
    //
    // The log was the channel #1445 shipped without: `calibrateSingleCamera` announces
    // every refusal it reaches as an ERROR, so a camera refused on the averaged frame and
    // on all twelve looks wrote FOURTEEN lines -- thirteen byte-identical refusals and
    // the summary below saying so -- and on all of #1631's default thirty-one, THIRTY-
    // THREE, where before #1445 an operator read one. A retry's
    // cost is supposed to be start-up seconds on a board already in trouble; it is not
    // supposed to be the log of the evening it is in trouble on.
    //
    // #1445: a look is not a fault, and the fault record is where that has to be said.
    //
    // `board_sight::recordFault` is first-fault-wins and `calibrateSingleCamera` calls it
    // on every refusal it reaches. So without this, a camera refused on look 1 and
    // calibrated on look 2 would leave BOARD FAULTED holding a sentence about a camera
    // that is scoring -- and, worse, would hold the slot against the real fault that comes
    // later, which on this board is #1388's `Moved`. What the looks record is dropped, and
    // the gate below records the board's real refusal, with every camera named (#1389), if
    // there is one.
    //
    // #1733: and so is what the FIRST PASS recorded about a camera a look then sealed,
    // which is the same hazard one step earlier. The sentence above was written about the
    // looks and kept the first pass whole -- but the first pass's refusal of a camera is
    // the one thing this function exists to overturn, so a camera refused on the averaged
    // frame and sealed by look 1 left `camera N did not calibrate` in the slot for the
    // life of the process. Measured on fork 778dd19: 1331 §5's edge clip was then refused
    // by the vote's arithmetic and said BOARD FAULTED about the rescued camera's framing;
    // rig-20260922, rescued 3 of 3 and later nudged, said BOARD FAULTED and STATUS= about
    // camera 1's averaged-frame coherence instead of BOARD MOVED. `faultAfterLooks` holds
    // the rule; a camera refused on every look keeps today's sentence.
    const string fault_before_looking = board_sight::faultDetail();
    const std::map<int, string> said_before_looking = board_sight::cameraFaults();

    // #1605: the budget, read once, and said when it is the pinned one (#1631).
    const int budget = furtherLookBudget();
    if (budget != kFurtherLooksPastAStandingDart)
    {
        log_warning("OD_LOOK_BUDGET=12 is set: a refused camera gets #1445's " + to_string(budget) +
                    " further looks and not the default " +
                    to_string(kFurtherLooksPastAStandingDart) +
                    ", so a dart standing through a camera's bull can outlast them -- the "
                    "default before #1631, kept as a pin (#1605)");
    }

    string names;
    for (size_t i : still_refused)
    {
        names += (names.empty() ? "" : ", ") + to_string((int)i + 1);
    }
    log_info("LOOK AGAIN: camera(s) " + names + " were refused on this start's averaged frame, "
             "which is one picture and not an evening. Up to " + to_string(budget) +
             " further looks, " + to_string(kFramesBetweenLooks) +
             " capture cycles apart, before any of them is set aside for the run");

    // #1456: every look that passes is a CANDIDATE, and the one sealed is chosen once the
    // budget is spent -- the highest R, a tie to the earliest look (look_choice.hpp holds
    // the rule and why the window is #1445's twelve even under #1605's 31, the default since #1631). Before this
    // the loop adopted the first look that passed, which made the seal whichever frame
    // first cleared the gate.
    struct Watched
    {
        size_t camera = 0;
        bool passed_within_selection = false;
        int looked_at = 0;
        vector<look_choice::Passed> passed;
        vector<DartboardCalibration> fits; // fits[k] is passed[k]'s calibration
        Mat last_picture;                  // turnaus#2093: this camera's last look
        Mat sealed_picture;                // turnaus#2094: the picture of the look the seal picks
    };
    const int selection = std::min(kFurtherLooks, budget);
    const bool first_wins = firstLookWins();
    if (first_wins)
    {
        log_warning("OD_LOOK_SEAL=first is set: a refused camera seals the first look that "
                    "passes and is not looked at again, as before #1456, rather than the "
                    "look with the highest R of the budget");
    }
    auto looks_at = [&](int look, const auto &w)
    {
        return first_wins ? look_choice::looksAtFirstWins(look, budget, !w.passed.empty())
                          : look_choice::looksAt(look, selection, budget, w.passed_within_selection);
    };
    vector<Watched> watched;
    for (size_t i : still_refused)
    {
        Watched w;
        w.camera = i;
        watched.push_back(w);
    }

    int looks_spent = 0;
    for (int look = 1; look <= budget; look++)
    {
        bool anyone = false;
        for (const Watched &w : watched)
        {
            anyone = anyone || looks_at(look, w);
        }
        if (!anyone)
        {
            break;
        }

        vector<camera::Frame> frames;
        for (int cycle = 0; cycle < kFramesBetweenLooks; cycle++)
        {
            frames = further_look();
        }
        looks_spent = look;

        const vector<Mat> images = camera::images(frames);
        for (Watched &w : watched)
        {
            const size_t i = w.camera;
            if (!looks_at(look, w))
            {
                continue;
            }
            if (i >= images.size() || images[i].empty())
            {
                // The camera has gone quiet between the average and now. That is not a
                // refusal and it is not agreement either; it is a look that did not
                // happen, and it costs the budget nothing to say so.
                continue;
            }

            w.looked_at++;
            w.last_picture = images[i]; // turnaus#2093: what the fit is given if every look refuses
            // `ARepeat`: this camera's refusal was said out loud once already, on the
            // averaged frame, and saying it again is the only thing a further look can
            // add that nobody wants. The sentence itself is unchanged and is still
            // written -- at DEBUG -- so `--debug` holds every word of every look. A look
            // that PASSES is announced by the candidate line below, so its narration is
            // not news either.
            DartboardCalibration fresh = geometry_calibration::calibrateSingleCamera(
                images[i], (int)i, false, geometry_calibration::RefusalIs::ARepeat);
            if (!fresh.sees_board)
            {
                continue;
            }

            const double r = fresh.wires.fit_coherence;
            w.passed.push_back({look, r});
            w.fits.push_back(fresh);
            // turnaus#2094: the seal's own choice, asked of the looks so far. It moves to a
            // look only when that look is the newest passed, so the last picture kept here is
            // the sealed look's, and one picture a camera is held rather than one a look.
            if ((first_wins ? look_choice::firstWins(w.passed) : look_choice::best(w.passed)) ==
                (int)w.passed.size() - 1)
            {
                w.sealed_picture = images[i];
            }
            if (look <= selection)
            {
                w.passed_within_selection = true;
            }
            // #1457: the bull this look measured is said HERE, because the look's own
            // "Camera N bull at" line is now at DEBUG (a further look does not re-narrate).
            // This line is the one place a passing look is news, and the bull is what tells
            // one candidate's geometry from another's -- 1456-bestlook reads it from here to
            // prove the seal is the sealed look's own calibration.
            log_info("LOOK AGAIN: camera " + to_string((int)i + 1) + " calibrated on look " +
                     to_string(look) + " of " + to_string(budget) + " at R=" + to_string(r) +
                     ", bull (" + to_string(fresh.bullCenter.x) + "," + to_string(fresh.bullCenter.y) + ")" +
                     (first_wins ? string(" -- the first look that passed, sealed (OD_LOOK_SEAL=first)")
                                 : string(" -- a candidate, not yet the seal: the camera is looked at to "
                                          "the end of the budget and the look with the highest R is "
                                          "sealed (#1456)")));
        }
    }

    // The only write in this function, and it is into a slot that held nothing a board can
    // be scored through: a refused calibration returns before the perspective fit and before
    // orientation, so there is no measurement here to overwrite. This is a FIRST calibration
    // for this camera, arriving late -- and it is the best of the looks, not the first.
    still_refused.clear();
    for (const Watched &w : watched)
    {
        const int k = first_wins ? look_choice::firstWins(w.passed) : look_choice::best(w.passed);
        if (k < 0)
        {
            still_refused.push_back(w.camera);
            continue;
        }
        calibrations[w.camera] = w.fits[k];
        if (w.camera < colour_pictures.size() && grey_fit::asked() != grey_fit::Mode::Always)
        {
            colour_pictures[w.camera] = w.sealed_picture; // turnaus#2094
        }
        string every;
        for (const look_choice::Passed &p : w.passed)
        {
            every += (every.empty() ? "" : " ") + to_string(p.look) + ":" + to_string(p.r);
        }
        // "of N" is the looks THIS camera was given, not the active budget: a camera that
        // passed within #1445's twelve is given twelve under either budget, so its line
        // reads the same under the default and the OD_LOOK_BUDGET=12 pin (1605-looks section E).
        const int given = (first_wins || !w.passed_within_selection) ? budget : selection;
        log_info("LOOK AGAIN: camera " + to_string((int)w.camera + 1) + " seals look " +
                 to_string(w.passed[k].look) + " of " + to_string(given) + " at R=" +
                 to_string(w.passed[k].r) +
                 (first_wins ? string(", the first of its ") + to_string(w.looked_at) +
                                   " looks to pass (OD_LOOK_SEAL=first; look:R " + every + ")"
                             : string(", the highest R of the ") + to_string((int)w.passed.size()) +
                                   " of its " + to_string(w.looked_at) + " looks that passed (a tie "
                                   "goes to the earliest look; look:R " + every + ")") +
                 ", so the averaged frame was a worse "
                 "reading than this one and not a camera that cannot be scored with (#1456)");
    }

    // turnaus#2093: THE FINAL REFUSAL. A camera every look refused is tried once with the
    // black-and-white fit, on its last look (geometry_calibration::rescueWithGreyFit), and is
    // the fit's at a match of OD_GREY_FIT_MIN or more. A camera a look calibrated never gets
    // here, so a board the colour method calibrates is measured as it always was.
    for (const Watched &w : watched)
    {
        if (std::find(still_refused.begin(), still_refused.end(), w.camera) != still_refused.end() &&
            geometry_calibration::rescueWithGreyFit(w.last_picture, (int)w.camera, calibrations[w.camera]))
        {
            still_refused.erase(std::find(still_refused.begin(), still_refused.end(), w.camera));
        }
    }

    vector<int> rescued;
    for (const Watched &w : watched)
    {
        if (std::find(still_refused.begin(), still_refused.end(), w.camera) == still_refused.end())
        {
            rescued.push_back((int)w.camera);
        }
    }
    board_sight::faultDetail() = board_sight::faultAfterLooks(fault_before_looking, said_before_looking, rescued);

    // #1605: A LOOK PAST #1445's TWELVE MEANS THE AVERAGED FRAME IS NO LONGER THE BOARD.
    // The twelve are the transient regime -- a frame's worth of glare or smear -- and
    // across them the averaged calibration frames are still a fair picture of the board
    // the detector will be watching. A camera that needed more than that was waiting out
    // something that STOOD on the board, and on rig-20260922 that was visit 1's darts:
    // they are in the averaged frames and gone by the look that calibrated camera 1. A
    // background with darts in it that the board no longer has reads their absence as an
    // arrival -- measured, the first publication of that run was the pulled 16 -- so the
    // background is re-taken here, the way the Scorer took the first one: thirty
    // consecutive reads averaged per camera. Never on a board whose looks ended within
    // twelve, so rig-20260918, rig-20260922's opening and every start before #1605 keep
    // the averaged calibration frames as their background, byte for byte. Unreachable
    // under the OD_LOOK_BUDGET=12 pin, whose budget IS twelve. Measured with and
    // without it on that run: without, the first publication is a phantom S16 at the
    // pulled dart's tip (660,369); with, it is gone and visit 2's three darts publish.
    if (looks_spent > kFurtherLooks)
    {
        const int kBackgroundFrames = 30;
        vector<Mat> sums;
        vector<int> counted;
        for (int n = 0; n < kBackgroundFrames; n++)
        {
            const vector<Mat> images = camera::images(further_look());
            if (sums.empty())
            {
                sums.resize(images.size());
                counted.assign(images.size(), 0);
            }
            for (size_t i = 0; i < images.size() && i < sums.size(); i++)
            {
                if (images[i].empty())
                {
                    continue;
                }
                Mat as_float;
                images[i].convertTo(as_float, CV_32F);
                if (counted[i] == 0)
                    sums[i] = as_float;
                else
                    sums[i] += as_float;
                counted[i]++;
            }
        }
        background_after_looks.assign(sums.size(), Mat());
        for (size_t i = 0; i < sums.size(); i++)
        {
            if (counted[i] > 0)
            {
                Mat mean = sums[i] / (float)counted[i];
                mean.convertTo(background_after_looks[i], CV_8U);
            }
        }
        log_info("LOOK AGAIN: the looks ran to " + to_string(looks_spent) + ", past #1445's " +
                 to_string(kFurtherLooks) + ", so the averaged calibration frames are no longer "
                 "the board this detector will watch; its background is re-taken from the " +
                 to_string(kBackgroundFrames) + " frames after the last look (#1605)");
    }

    if (!still_refused.empty())
    {
        string left;
        for (size_t i : still_refused)
        {
            left += (left.empty() ? "" : ", ") + to_string((int)i + 1);
        }
        // #1389: the count is the less useful half, and the reason each camera was refused
        // is already on that camera's own ERROR line. What this adds is the one thing that
        // line cannot say -- that it was asked more than once and answered the same way,
        // which is what tells a transient from a camera to go and look at.
        //
        // "each camera's own line above" is now true of exactly one line per camera, and
        // it did not use to be: this sentence was written for the log #1445 meant to
        // produce and shipped into one where each camera had one per look. Where the
        // further looks' lines went is said out loud, because a reader who needs a look-by-look
        // account should not have to guess that it exists.
        log_error("LOOK AGAIN: camera(s) " + left + " were refused on the averaged frame and on all " +
                  to_string(looks_spent) + " further looks, so they are set aside for this run; "
                  "the reason is on each camera's own line above and is the thing to act on. "
                  "What each further look measured is at DEBUG, under --debug");
    }
}

// Constructor
GeometryDetector::GeometryDetector(bool debug_mode, int target_width, int target_height, int target_fps)
    : initialized(false), calibrated(false), debug_mode(debug_mode), target_width(target_width), target_height(target_height), target_fps(target_fps)
{
}

/**
 * turnaus#1820: the takeout that reconciled with the darts still in the board.
 *
 * Live on casual board 20 (2026-10-11 00:57:20) the END reconciled CLEAN BY REVERSION on all
 * three cameras with 10,468 / 9,461 / 11,124 px still over the reference (ceilings 183 / 213 /
 * 217): the T10 had been pulled, the S7 and the S4 had not. #1518 adopted those frames as
 * clean, so pulling the S7 and the S4 afterwards was a change at their own pixels, and the
 * next two windows published an S7 0.0 px and an S13 9.2 px from them. They took two of the
 * next visit's three slots, and its real second dart was held at DART_3. The next END left
 * 10,461 / 9,464 / 11,126 px: the same two silhouettes, absent now against a reference that
 * held them.
 *
 * `OD_REREAD_HOLD`:
 *   off (default)  as before
 *   on             a dart published from CLEAN, before anything else this visit and within
 *                  rereadHorizonMs() of a reversion END, within rereadRadiusPx() through the
 *                  same camera of a dart of the visit that END closed, is not published,
 *                  and the board's advance is withdrawn (dart_processing::withdrawCalledDart):
 *                  it stays CLEAN
 * `OD_REREAD_CENSUS=1` prints one I1820REREAD line for every dart published (or held) while
 * the hold is armed, with the distance it read, whatever the switch.
 */
static bool rereadHoldOn()
{
    static const bool v = []
    {
        const char *e = getenv("OD_REREAD_HOLD");
        const bool on = e && string(e) == "on";
        if (on)
        {
            log_info("OD_REREAD_HOLD=on: a first dart within " + to_string(dart_processing::rereadHorizonMs()) +
                     " ms after a reversion END, within " + to_string((int)dart_processing::rereadRadiusPx()) +
                     " px of a dart the visit that END closed published through the same camera, is that "
                     "dart being pulled and is held (turnaus#1820)");
        }
        return on;
    }();
    return v;
}

static bool rereadCensusOn()
{
    static const bool v = []
    {
        const char *e = getenv("OD_REREAD_CENSUS");
        return e && string(e) == "1";
    }();
    return v;
}

// turnaus#1820: what the board published this visit and the last. One board per process.
static dart_processing::RereadMemory reread_memory;

static bool rereadIsHeld(const dart_processing::DartStateResult &dart_result,
                         const score_processing::ScoreResult &score_result)
{
    // Asked first, so the switch's startup line is said on a run where nothing is held.
    const bool hold_on = rereadHoldOn();
    const long long now_ms = od_clock::now_ms();
    if (score_result.score == "END")
    {
        reread_memory.ended(dart_result.reversion_end, now_ms);
        return false;
    }
    const int camera = score_result.camera_index;
    const cv::Point2f at = score_result.pixel_position;
    const bool armed = reread_memory.armed;
    const bool reread =
        dart_processing::isARereadAfterTakeout(reread_memory, dart_result.previous_state, camera, at, now_ms);
    const bool hold = reread && hold_on;
    if (rereadCensusOn() && armed)
    {
        char buf[240];
        snprintf(buf, sizeof(buf),
                 "I1820REREAD %s->%s score=%s camera=%d at=(%.0f,%.0f) nearestPx=%.1f sinceEndMs=%lld reread=%d held=%d",
                 dart_processing::getDartBoardStateName(dart_result.previous_state).c_str(),
                 dart_processing::getDartBoardStateName(dart_result.current_state).c_str(),
                 score_result.score.c_str(), camera + 1, at.x, at.y,
                 dart_processing::nearestSameCameraPx(camera, at, reread_memory.closed), now_ms - reread_memory.ended_ms,
                 reread ? 1 : 0, hold ? 1 : 0);
        log_info(buf);
    }
    if (!hold)
    {
        reread_memory.published(camera, at);
        return false;
    }
    char buf[96];
    snprintf(buf, sizeof(buf), "%.1f px", dart_processing::nearestSameCameraPx(camera, at, reread_memory.closed));
    log_info("I1820 REREAD HELD: " + score_result.score + " at (" + to_string((int)at.x) + "," + to_string((int)at.y) +
             ") through camera " + to_string(camera + 1) + " is " + buf + " from a dart the visit before published, " +
             "and the END that closed it reconciled by reversion with its cameras still over their reference: " +
             "that dart is being pulled, not thrown, so it is not published and the board stays " +
             dart_processing::getDartBoardStateName(dart_result.previous_state) + " (turnaus#1820)");
    return true;
}

// Main process method - simplified to basic structure
DetectorResult GeometryDetector::process(const vector<camera::Frame> &frames)
{
    // The three vision stages read a camera's position in this vector as its identity, so
    // the images are handed down in their own slots; a camera that did not produce a frame
    // leaves an empty Mat where its image would be.
    const vector<Mat> images = camera::images(frames);

#ifdef DEBUG_VIA_VIDEO_INPUT
    if (!images.empty() && raw_streamer)
    {
        Mat combined_raw = debug::createCombinedFrame(images, "RAW");
        raw_streamer->push(combined_raw);
    }
#endif

    DetectorResult result;

    if (!calibrated || camera::validCount(frames) == 0)
    {
        return result;
    }

    // Process motion session - all motion logic is now handled in motion_processing.
    // #1339: motion is a fraction of the board rather than of the frame, and this is
    // where the board reaches it. Calibration fitted the outer edge of the double ring
    // per camera already; it is read out of `calibrations` in the same slot the camera's
    // image is in, so a camera that never fitted a board hands down `known` false and
    // abstains from the figure rather than being measured against a frame it barely
    // fills. Built once, because a calibration does not change under a running board.
    if (board_extents.size() != calibrations.size())
    {
        board_extents.assign(calibrations.size(), motion_processing::BoardExtent());
        for (size_t i = 0; i < calibrations.size(); i++)
        {
            board_extents[i].known = calibrations[i].sees_board && calibrations[i].ellipses.hasValidDoubles;
            board_extents[i].edge = calibrations[i].ellipses.outerDoubleEllipse;
        }
    }
    motion_processing::MotionResult motion_result = motion_processing::processMotion(images, background_frames, board_extents, debug_mode);

    // Process dart state detection
    // #1345: the same boards, for the same reason, one stage on. Until #1345 this stage
    // decided whether a camera had seen a dart from a percentage of the whole frame,
    // which is the denominator #1339 took out of the stage above it.
    dart_processing::DartStateResult dart_result = dart_processing::processDartState(images, background_frames, board_extents, motion_result.motion_finished, debug_mode);

    // Process scoring using the new scoring system
    cycle_cost::Scope score_timer(cycle_cost::SCORE);
    score_processing::agreeInBoardPlane(dart_result, calibrations); // turnaus#1993: nothing unless switched on
    score_processing::ScoreResult score_result = score_processing::processScore(background_frames, dart_result, calibrations, debug_mode);
    score_timer.stop();

    // turnaus#1820: a dart of the visit a reversion END closed, read again as it is pulled.
    if (score_result.valid && rereadIsHeld(dart_result, score_result))
    {
        dart_processing::withdrawCalledDart(dart_result);
        return result;
    }

    // Only return result if scoring system says it's valid (state changed)
    if (score_result.valid)
    {
        result.dart_detected = true;
        result.score = score_result.score;
        result.position = score_result.pixel_position;
        result.confidence = score_result.confidence;
        result.camera_index = score_result.camera_index;
        // #1186: the board-frame fields ride beside the pixels they were derived with.
        result.ring = score_result.ring;
        result.segment = score_result.segment;
        result.board_radius_known = score_result.board.has_radius;
        result.board_angle_known = score_result.board.has_angle;
        result.board_radius = score_result.board.radius;
        result.board_angle = score_result.board.angle;
        // #1556: the crossing rides beside them, from the same decision. Absent on a
        // vote publish, which measured no millimetre position to be uncertain about.
        result.boundary_flagged = score_result.boundary_flagged;
        result.alternative_score = score_result.alternative_score;
        result.boundary_kind = score_result.boundary_kind;
        result.boundary_mm = score_result.boundary_mm;
        result.uncertainty_mm = score_result.uncertainty_mm;
        // #1721: the ranked candidates, for the Turnaus body and nothing else.
        result.candidates = score_result.candidates;
        // #1787: the rest of the account, for the Turnaus body and nothing else.
        result.path = score_result.from_geometry ? "geometry" : "vote";
        result.degraded = score_result.degraded;
        result.cameras_used = score_result.cameras_used;
        result.crossing_deg = score_result.crossing_deg;
        result.agreeing = score_result.agreeing;
        result.lone_wire_mm = score_result.lone_wire_mm;
        result.ring_wire_mm = score_result.ring_wire_mm;
        result.window_ordinal = score_result.window_ordinal;
        result.rim_contradicts = score_result.rim_contradicts; // turnaus#1873
        // The instant the frames behind this score were acquired, from the backend.
        result.timestamp = camera::newestInstantUs(frames);

        // turnaus#1911: why each camera did or did not offer a line to this dart, with the
        // straightness and elongation figures, one line per published dart, always. An END
        // (a takeout) is not a dart and offered no line to anything, so it has none.
        std::vector<shaft_axis::RefusalSlot> slots;
        for (const dart_processing::CameraDetectionResult &r : dart_result.camera_results)
        {
            shaft_axis::RefusalSlot slot;
            slot.frameAvailable = r.frame_available;
            slot.rimOnly = r.rim_only;
            slot.axis = r.axis;
            slots.push_back(slot);
        }
        if (score_result.score != "END")
        {
            log_info(shaft_axis::refusalCensusLine(score_result.window_ordinal, result.path, score_result.score,
                                                   score_result.board.has_radius, score_result.board.radius,
                                                   shaft_axis::straightGatePx(), slots));
        }
    }

    return result;
}

// Main initialization method
/**
 * #1363: the operator's orientation anchors, applied to whatever calibration this start
 * holds -- measured fresh or read from the cache, which is why this is a function called
 * on both paths rather than a block inside one of them, and applied AFTER the cache is
 * written, so the file keeps pure measurement and the statement lives in configuration.
 *
 * OD_CAMERA_WEDGES is a comma list, one entry per camera in camera order: the wedge
 * NUMBER at the bottom of that camera's image, read off the setup view once; 0 or blank
 * for a camera the operator does not anchor ("9,0,3" anchors cameras 1 and 3). It
 * exists because the clip-wire heuristic's premise is a board's four visible mounting
 * clips, and on the maintainer's Winmau Blade 6 over a black surround the finder sees
 * ONE clip where both classification branches demand exactly four -- so no camera could
 * anchor, and every dart of the first live scoring run published as the asserted 20.
 * The cameras are fixed to the rig's frame (ADR-0079), so the anchor is a fact an
 * operator can state once and the board can hold.
 *
 * A measured anchor wins over a stated one, a wedge no board carries is refused by
 * name, and a camera with no south wire to index from keeps no anchor at all.
 */
void GeometryDetector::applyConfiguredAnchors()
{
    const char *env = getenv("OD_CAMERA_WEDGES");
    if (!env || !*env)
    {
        return;
    }
    const string spec(env);
    for (size_t i = 0; i < calibrations.size(); i++)
    {
        const int wedge = orientation_processing::configuredSouthWedge(spec, (int)i);
        if (wedge == 0)
        {
            continue;
        }
        if (wedge < 0)
        {
            log_error("ORIENTATION: the OD_CAMERA_WEDGES entry for camera " + to_string(i + 1) +
                      " is not a number a dartboard carries; that camera stays unanchored");
            continue;
        }
        DartboardCalibration &calibration = calibrations[i];
        if (calibration.orientation.anchored)
        {
            log_info("ORIENTATION: camera " + to_string(i + 1) + " is already anchored by its own "
                     "measurement; the configured wedge " + to_string(wedge) + " is not applied");
            continue;
        }
        const int wires = (int)calibration.wires.wireEndpoints.size();
        const int index = orientation_processing::wedge20WireFromSouthWedge(
            calibration.orientation.southWireIndex, wedge, wires);
        if (index < 0)
        {
            log_warning("ORIENTATION: camera " + to_string(i + 1) + " has no south wire to anchor "
                        "the configured wedge " + to_string(wedge) + " against");
            continue;
        }
        calibration.orientation.wedge20WireIndex = index;
        calibration.orientation.wedgeNumber = wedge;
        calibration.orientation.cameraPosition = orientation_processing::CameraPosition::CONFIGURED;
        calibration.orientation.anchored = true;
        log_info("ORIENTATION: camera " + to_string(i + 1) + " anchored by configuration: wedge " +
                 to_string(wedge) + " at its image south, so the 20 is wire index " + to_string(index) +
                 " of " + to_string(wires));
    }
}

bool GeometryDetector::initialize(const vector<camera::Frame> &calibration_frames, double capture_fps)
{
#ifdef DEBUG_VIA_VIDEO_INPUT
    // #812: the raw camera feed. It was behind the build define alone, so a dev
    // build opened it with no --debug on the command line. Both, now.
    if (debug_mode)
        raw_streamer = make_unique<streamer>(8081, capture_fps);
    cv::Mat startup_img_raw(target_height, target_width, CV_8UC3, cv::Scalar::all(0));
    cv::putText(startup_img_raw, "Raw Cameras", {50, 100}, cv::FONT_HERSHEY_SIMPLEX, 1.2, {0, 255, 0}, 2);
#endif

    vector<Mat> initial_frames = camera::images(calibration_frames);

    // #1330: the call is here rather than commented out, and what it does is decided by
    // --reuse-calibration. The line above it had been a comment since before #1317, so the
    // board wrote a file on every successful calibration and read it never: it paid the
    // eight and a half seconds on every start and got nothing for the file, and the latent
    // std::string in the file was latent only because of a comment character.
    //
    // It can be read now because utils/cache.hpp's header and the two static_asserts under
    // DartboardCalibration are between it and the pointer that used to be in it. It is not
    // read by DEFAULT because the file cannot say whose geometry it is -- measured in
    // cache.hpp, five starts of testers/i1318_run.sh in one directory, four of them
    // scoring through the first one's board. A camera nudged since the file was written is
    // a calibration that is wrong and looks right, which is the class of fault ADR-0055
    // says must not be able to look trustworthy, and nothing here can see it. So when an
    // operator does ask, the board says on that start that it did not look at the picture
    // and how old the geometry it is scoring with is.
    calibrations = cache::geometry::load(initial_frames);

    // #1372: WHERE THE GEOMETRY CAME FROM IS THE ONLY THING THIS FLAG DECIDES.
    //
    // Until #1372 the branch below was a second, shorter `initialize`: it loaded the file,
    // applied the anchors, set `calibrated = true` and RETURNED -- so a board that came up
    // on a cached calibration was asked neither of the two arithmetics further down. Not
    // whyNoEventIsPossible (#1338, as amended by #1348), and not whyNoStateChangeIsPossible
    // (#1348). A board restarted on a cache could therefore beat READY while unable to
    // score a single dart, which is the exact state #1338 exists to refuse, and nothing in
    // the program would have said a word about it.
    //
    // The repair is structural rather than a copy of the gate into this branch, and that is
    // the point of the issue rather than a preference. A copied rule is two rules that
    // agree today: #1353 moved `min_cameras_for_event` and #1348 had to chase the
    // consequence one stage on, and a second copy of the census here is exactly what that
    // chase would have missed. So this branch now produces `calibrations` and nothing else,
    // which is all the measuring branch below it produces either, and BOTH fall into one
    // gate that counts the cameras, asks both arithmetics, writes `scoring_with` and
    // records the fault. There is one `calibrated =` in this function.
    const bool from_cache = !calibrations.empty();
    if (from_cache)
    {
        uint64_t written = 0;
        for (const auto &calibration : calibrations)
            written = max(written, calibration.timestamp);
        const uint64_t now = (uint64_t)time(nullptr);
        const long long age_minutes = written > 0 && now > written ? (long long)((now - written) / 60) : -1;

        log_info("Using the cached calibration for " + to_string(calibrations.size()) +
                 " cameras: this start did not look at the board" +
                 (age_minutes >= 0 ? ", and the geometry it is scoring with was measured " +
                                         to_string(age_minutes) + " minutes ago"
                                   : "") +
                 ". Delete cache/ to calibrate again.");

        // turnaus#1992: a start on the cache (--reuse-calibration) looks at no board, so
        // the ring line a fresh look prints (geometry_calibration.cpp, STEP 10) would
        // never be said on it -- and a cached map is the one a nudged camera makes wrong
        // while it looks right. Under OD_RING_CENSUS=on it is said here: this start's own
        // frames, through the cached map. Measurement only; unset, nothing.
        if (ring_census::isOn())
        {
            const board_model::BoardProfile profile =
                board_model::profileFromSpec(perspective_processing::DartboardSpec());
            const double ringMm[4] = {profile.innerTripleRadiusMm, profile.outerTripleRadiusMm,
                                      profile.innerDoubleRadiusMm, profile.outerDoubleRadiusMm};
            for (size_t i = 0; i < calibrations.size() && i < initial_frames.size(); i++)
            {
                if (initial_frames[i].empty() || !calibrations[i].sees_board)
                {
                    continue;
                }
                const board_model::BoardFit fit = board_model::fitBoardToCamera(
                    profile, calibrations[i], wire_processing::conicOfDoublesFor(calibrations[i]));
                if (!fit.planeBuilt)
                {
                    continue;
                }
                log_info("Camera " + to_string(i + 1) + " (cached map) " +
                         ring_census::story(ring_census::read(
                             initial_frames[i], fit.plane.Hinv, fit.unitPerMm,
                             geometry_calibration::planeBullOf(calibrations[i]), ringMm)));
            }
        }

        // Load background frames
        background_frames = cache::geometry::loadBackgroundFrames();

        // #1372: a cached calibration for a camera that produced no frame THIS start is a
        // camera that did not calibrate this start, and it is written down as one here so
        // that the census below can be asked of `calibrations` alone -- the same question,
        // off the same field, whichever branch filled it in.
        //
        // The measuring branch gets this for free: calibrateMultipleCameras leaves
        // `sees_board` false for an empty frame and says so by name. The file cannot,
        // because it was written on a start where that camera was answering. Left alone it
        // is the one way the two populations could differ: a silent camera would carry a
        // cached board into `voting`, and both quorums would be measured against a camera
        // that can never spike and never vote, which is the very over-count #1348 separated
        // the three populations to stop.
        //
        // NOTE for a reviewer, and it is the thing to argue with: this writes a camera off
        // for the life of the run on the strength of the calibration frames, exactly as the
        // measuring branch does. A camera that is unplugged at start and plugged back in
        // during the evening is therefore not counted here -- #899's review is what brings
        // a board back, not this function.
        for (size_t i = 0; i < calibrations.size(); i++)
        {
            if (!calibrations[i].sees_board)
            {
                continue;
            }
            if (i >= initial_frames.size() || initial_frames[i].empty())
            {
                log_warning("Camera " + to_string(i + 1) + " produced no frame this start, so the "
                            "cached calibration for it cannot be scored with; that camera abstains");
                calibrations[i].sees_board = false;
            }
        }

        // #1676: a cache written before the board was forced to the Blade 6 can hold a
        // star camera anchored by its clip wires; set it aside as a fresh start would, and
        // anchor it by the reading cached beside it. Before the operator's anchors, so
        // OD_CAMERA_WEDGES still reaches a camera this leaves unanchored.
        for (size_t i = 0; i < calibrations.size(); i++)
        {
            orientation_processing::forceTheBoardOnACachedCalibration(calibrations[i], (int)i);
        }

        // #1363: the operator's anchors apply to a cached calibration exactly as to a
        // fresh one -- the cache holds measurement, the statement lives in configuration.
        applyConfiguredAnchors();

        // ---- #1372 instrumentation, and NOT a feature. The same shape as OD_DROP_CAM and
        // OD_BLIND_AFTER, and named so that nobody can read it as a choice an operator has
        // to make. It restores this branch to exactly what it was before this issue: the
        // board admitted on the strength of the file, with neither arithmetic asked.
        //
        // #1348 had a real flag to falsify against, OD_STATE_QUORUM. There is no real flag
        // here -- what #1372 changed is a control-flow fact, not a rule with a constant --
        // so the only way to show that the gate is what refuses the board is to make the
        // gate unreachable on this path and watch the same binary, on the same footage,
        // beat READY again. Without this, the harness's refusal is a claim about a build.
        const char *skip = getenv("OD_CACHE_SKIPS_THE_GATE");
        if (skip && string(skip) == "1")
        {
            log_warning("OD_CACHE_SKIPS_THE_GATE is set: this start is admitted on the cached "
                        "calibration alone, as it was before #1372, and no arithmetic has been "
                        "asked about whether it can score");
            initialized = true;
            calibrated = true;
            start_report::calibrationWas("REUSED", {}); // turnaus#2096: this exit skips the seal below
            return true;
        }
    }

    // #1372: one gate, two sources. `from_cache` short-circuits the frame count because a
    // cache that loaded at all was already checked against this run's frames in
    // cache::geometry::load -- the camera count and every answering camera's resolution --
    // and the board it describes is a thing this board can be refused for, which is what
    // the gate is for.
    if (from_cache || camera::validCount(calibration_frames) > 0)
    {
        if (!from_cache)
        {
            log_info("Performing immediate calibration...");

            calibrations = geometry_calibration::calibrateMultipleCameras(
                initial_frames,
                debug_mode,
                target_width,
                target_height);

            // turnaus#2094: what each camera the colour method calibrated was calibrated
            // from, for the check after the seal. Under OD_GREY_FIT=always no camera is.
            colour_pictures.assign(calibrations.size(), Mat());
            for (size_t i = 0; i < calibrations.size() && i < initial_frames.size(); i++)
            {
                if (calibrations[i].sees_board && grey_fit::asked() != grey_fit::Mode::Always)
                {
                    colour_pictures[i] = initial_frames[i];
                }
            }

            // #1445: and a second picture for any camera that slot is still empty for.
            //
            // HERE, and the position is the argument rather than a detail. It is after
            // the first pass, so a camera that calibrated is already done and is not
            // looked at; it is before the gate below, so the census, both arithmetics and
            // `scoring_with` are all asked of the cameras this board really ended up
            // with; and it is before `sealed_geometry` is taken at the end of this
            // function, so there is no geometry yet for a later look to have departed
            // from. ADR-0080 §2 is about a board changing its mind after it has decided;
            // this is the deciding.
            //
            // It is on the MEASURING path only. A cached start did not look at the board
            // at all (#1372) and a second look it did not take could not be written into a
            // file it is not writing; a camera missing from a cache is the case #1372
            // handed to #899's review, and it still is.
            lookAgainAtRefusedCameras();

            // And only now the census, because only now is the answer final (#1318,
            // #1338, #1389). See the note where this used to be printed.
            geometry_calibration::sayWhichCamerasSeeTheBoard(calibrations);
        }

        // #1318, standing on 74be46f rather than reverting it. That commit replaced
        // `calibrated = !calibrations.empty()` -- one object per non-empty frame counted
        // as success -- with "one calibration per camera that produced a frame, and
        // `hasValidDoubles` on every one". The half of it that matters is kept whole and
        // moved to where the evidence is: `hasValidDoubles` is now one of the things
        // board_look asks of each camera, a camera that fails it is refused BY NAME at
        // the moment it is looked at, and a refused camera abstains from scoring for the
        // life of the run. So a board can no longer calibrate on nothing usable.
        //
        // What is deliberately different is the quantifier. `all_of` over every camera
        // is what made the rig in #1318 report `BOARD FAULTED: this board is running and
        // cannot see` while two of its three cameras were pointed at the dartboard and
        // had calibrated cleanly at 68 and 103 boundary points -- true, and about the
        // webcam, and unsayable from the message. One camera that cannot see is now one
        // camera that is named and set aside.
        //
        // Two smaller notes on what is not carried over. `calibrations.size() ==
        // validCount(...)` cannot be asked any more and does not need to be: a slot is
        // kept for every camera including the ones that produced no frame, precisely so
        // that score_processing's calibrations[i] stays the camera at position i, and a
        // slot with no frame is a camera that sees nothing and is counted as such.
        // And `wires.wireEndpoints.size() >= 16` was dropped rather than moved, because
        // it was `std::array<Point2f, 20>` and therefore the constant 20 and always true.
        // #1317 has since given that count a real value and put the question where the
        // evidence is, the way #1318 did with hasValidDoubles: calibrateSingleCamera
        // refuses a camera whose wire stage found fewer than
        // wire_processing::kWiresRequired boundaries, by name and with the count, and a
        // refused camera does not set sees_board. So it is asked here too now, through
        // the same `seeing` count as everything else, and there is still nothing in this
        // function that needs to know what a wire is.
        //
        // #1338 STANDS ON BOTH AND CHANGES NEITHER QUANTIFIER. What it adds is the
        // question neither commit asked: whether enough cameras ANSWERED. #1318 dropped
        // `calibrations.size() == validCount(...)` for the right reason -- a slot is kept
        // for every camera -- but the count of cameras that produced a frame went with
        // it, and nothing else in the program was asking. On the maintainer's rig on
        // 2026-09-18 two of three cameras delivered no frames (#1319), camera 1 calibrated
        // cleanly, and this gate said yes: `1 of 3`, `Scorer running with 3 cameras`, and
        // a READY beat to Turnaus from a board in which no dart could ever be scored.
        //
        // The two questions are about different things and are both asked, separately:
        //
        //   SEEING   how many cameras have geometry to score a tip against. One is
        //            enough -- #1318's `cameras_that_must_see`, unchanged and deliberate.
        //            A camera with no dartboard in its picture abstains for the life of
        //            the run and the others carry on without it.
        //
        //   ANSWERING how many cameras produced a frame at all. This is not a count of
        //            objects and not a second opinion about sight: it is a PREREQUISITE
        //            for the count below it. A silent camera's background is empty for
        //            the whole run, so it can never spike and never vote.
        //
        //   VOTING   how many cameras have BOTH -- a frame and a fitted board. #1348:
        //            this is the population both quorums in the detection chain are
        //            really about, and until it was counted here neither was measured
        //            against it. Since #1339 a camera with no fitted board abstains from
        //            the motion figure, so this is the ceiling on `cameras_that_spiked`
        //            against `min_cameras_for_event`; since #1354 it abstains from the
        //            dart-state vote, so it is also the ceiling on `moves_up` and
        //            `goes_clean` against the quorum in dart_processing.hpp. Each
        //            threshold is asked in the file its own constant lives in.
        //
        // THE SENTENCE THAT USED TO BE HERE said a partial calibration may still score
        // because "three answering cameras of which one sees the board can form an event
        // on the three and score it on the one". #1339 made that false -- a camera with
        // no board has no scale to take a ratio against and abstains, so the event can
        // only ever be formed on the ONE -- and #1353, by moving `min_cameras_for_event`
        // to 1, made the correction cost nothing: that board still calibrates, on
        // arithmetic that is now true.
        //
        // What #1353 also did was move the binding arithmetic one stage on with nothing
        // asking it. A board with one voting camera forms events happily and cannot move
        // its own state -- the vote takes 2 -- so it holds CLEAN for ever and cannot see
        // a takeout either, and it passed this gate and beat READY. That is #1348's
        // title, and `whyNoStateChangeIsPossible` is it asked out loud. It is asked HERE,
        // beside the other one, because both are claims about the board for the life of
        // the run; the per-window case, where a camera stops contributing frames
        // mid-round, is accounted for in that window's own STATE VOTE line.
        //
        // So a partial calibration MAY still score and that is still the decision -- what
        // it may not do is claim health it has not got, and this is where that claim is
        // made: `initialize` returning false is what sets `board_sight::faulted()` in
        // Scorer's constructor, which is what makes the beat ERROR rather than READY.
        //
        // NOTE for a reviewer: with the vote's floor at 2, `cameras_that_must_see = 1` no
        // longer decides anything by itself -- a board with one voting camera is refused
        // by the vote's arithmetic before this constant is reached. #1338's author
        // flagged that constant as the thing somebody might want to reverse; #1348
        // reverses its EFFECT without touching it, and the place to argue with that is
        // the floor in DartParams, where the reason is written.
        //
        // #1389: and that is what this constant now says. It is `camera_quorum::cameras()`
        // -- two -- read here, by the dart event's census in motion_processing and by the
        // state vote's floor in dart_processing, so the three cannot drift apart again.
        // The value moved from 1 to 2 and nothing about which boards are admitted moved
        // with it: `voting` is counted inside `sees_board`, so voting >= 2 implies
        // seeing >= 2, and every board this line now refuses was already refused by the
        // vote's arithmetic below. That is ADR-0081's "this makes the admission gate say
        // what the rest of the code already enforces", and it is why the change is safe
        // to make and worth making -- the gate that decides is the gate that says so.
        const int cameras_that_must_see = camera_quorum::cameras();
        int seeing = 0;
        int voting = 0;
        // #1389 / ADR-0081 §3: why each camera cannot vote, in that camera's own slot,
        // empty where it can. The words are board_look's (#1318, and #1392 after it) and
        // are not retyped: `NoFrame` sends somebody to the USB bus and to #1319, and a
        // refused ring sends them to the aim and the lighting. "A message saying only two
        // of three has told nobody anything."
        vector<string> why_each_camera;
        for (const auto &calibration : calibrations)
        {
            const bool can_vote = calibration.sees_board && calibration.ellipses.hasValidDoubles;
            if (calibration.sees_board)
            {
                seeing++;
                // The same two questions BoardExtent::known is built from in process().
                if (calibration.ellipses.hasValidDoubles)
                {
                    voting++;
                }
            }
            string reason = board_look::refusal(calibration.look);
            if (reason.empty() && !can_vote)
            {
                // board_look admitted this camera and the ellipse stage did not fit its
                // doubles ring, so it has no scale to measure a ratio against and it
                // abstains from both quorums (#1339, #1354). Saying nothing here would
                // leave a camera named in the count and absent from the reasons.
                reason = "is looking at the dartboard but its doubles ring was not fitted, "
                         "so it has nothing to measure a dart against and abstains";
            }
            why_each_camera.push_back(reason);
        }

        const int camera_slots = (int)calibrations.size();
        const int answering = (int)camera::validCount(calibration_frames);
        const string no_event_possible = motion_processing::whyNoEventIsPossible(camera_slots, voting);
        // #1348's falsification: under OD_STATE_QUORUM=absolute this gate is not asked at
        // all, which is what it was before this issue, so the board that cannot move its
        // own state calibrates and beats READY again on this same binary.
        const string no_state_change_possible =
            dart_processing::stateQuorumIsAbsolute()
                ? string()
                : dart_processing::whyNoStateChangeIsPossible(camera_slots, voting);

        const string too_few_see =
            camera_quorum::whyTooFewCamerasSee(camera_slots, seeing, cameras_that_must_see);
        calibrated = too_few_see.empty() && no_event_possible.empty() &&
                     no_state_change_possible.empty();

        // #1338: said once, by the thing that decided it, so that Scorer has a census to
        // repeat rather than a camera count of its own to disagree with.
        scoring_with = to_string(seeing) + " of " + to_string(camera_slots) + " cameras" +
                       (answering < camera_slots
                            ? " (" + to_string(camera_slots - answering) + " produced no frame)"
                            : (seeing < camera_slots
                                   ? " (" + to_string(camera_slots - seeing) + " not looking at the dartboard)"
                                   : ""));

        // #1474: the same census as three machine counts, for the heartbeat -- the half
        // #1343 built a page for and no board has ever sent. `scoring_with` above is a
        // SENTENCE, for a console in the room with the board; this is the number, for the
        // marking page at the oche, which is where the person who can do something about
        // it is standing.
        //
        // IT IS SAID HERE AND NOT BESIDE THE `SCORING:` LINE, which is the other candidate
        // site and is wrong for one reason: that line is inside the `if (calibrated)`
        // branch below, and a board that did NOT calibrate is exactly the board whose
        // count somebody needs. *This board is calibrating on one of three* is a sentence
        // a person at the oche can act on; withholding the count from every state that has
        // a remedy would leave the number arriving only for boards that did not need it.
        //
        // `scoring` IS #1451'S COUNT AND NOT `voting`, and the two are a real choice.
        // `voting` is the cameras that can vote on what is ON the board -- they spike,
        // they see a dart appear and be taken out -- and it is the population the server's
        // own wording names ("contributing spikes"). But #1451 measured what that
        // over-counts: a camera whose wire ring is not whole spikes happily and
        // `scorePoint` then returns a MISS from it at every dart, so a three-camera board
        // silently becomes a two-camera board and goes on reporting three. Drawing THAT
        // board as whole on the marking page is the failure #1343 exists to remove,
        // reintroduced one field over. `camerasThatCanScoreAPoint` is a strict subset of
        // `voting` -- both ask `sees_board && hasValidDoubles`, this one asks the ring as
        // well -- so the choice can only ever under-claim and never draw a broken board as
        // healthy, which is the direction to be wrong in.
        //
        // `dark` is the cameras that delivered NO FRAME AT ALL, which is the same
        // `answering` the sentence above counts with. Turnaus keeps it apart from the rest
        // of what is missing because the two remedies differ and send a person to
        // different ends of the room: nothing at all is cabling or bus bandwidth (#1319,
        // where a USB hub took two out), frames that would not calibrate is aim, framing
        // or lighting (#1340).
        //
        // The arithmetic Turnaus asks of the triple holds here by construction rather than
        // by luck: a camera with no frame is refused by `board_look` with `NoFrame`, which
        // clears `sees_board`, and the cached path clears it too (#1372) -- so no dark
        // camera is ever counted scoring, and `scoring + dark <= fitted` cannot be
        // violated by any board this branch can build.
        board_sight::countCameras(camera_slots,
                                  score_processing::camerasThatCanScoreAPoint(calibrations),
                                  camera_slots - answering);

        // #1372: the two refusals below are the same refusal, and they name their subject
        // so that an operator reading a log knows whether to go and look at the cameras or
        // to delete cache/. `board_sight::recordFault` is handed the arithmetic sentence
        // alone either way, so BOARD FAULTED reads identically on both paths -- the reason
        // a board cannot score is a fact about the board, not about where its numbers came
        // from.
        const string refusal_opening = from_cache
                                           ? "The cached calibration cannot be scored with: "
                                           : "Initial calibration failed: ";

        if (calibrated)
        {
            if (!from_cache)
            {
                // Save frames as background (for dart detection). #1372: the cached branch
                // already has its backgrounds out of the file, and the frames this start
                // took are not the frames its geometry was measured on.
                background_frames.clear();
                for (size_t i = 0; i < initial_frames.size(); i++)
                {
                    // #1605: a camera whose re-taken background came back empty keeps
                    // the averaged frame, so a slot is never emptier than it was.
                    const bool retaken = i < background_after_looks.size() && !background_after_looks[i].empty();
                    background_frames.push_back(retaken ? background_after_looks[i].clone()
                                                        : initial_frames[i].clone());
                }
            }

            // #1372: the same verdict, named for where the geometry came from, because an
            // operator who passed --reuse-calibration needs to know that the board he is
            // about to throw at was admitted on a measurement no camera took tonight.
            log_info(string(from_cache ? "Cached calibration accepted on " : "Initial calibration completed successfully on ") +
                     to_string(seeing) + " of " + to_string((int)calibrations.size()) + " cameras");

            // #1338: a board that is scoring with fewer cameras than it has says so once,
            // here, where the number was decided. It is a WARN rather than an ERROR
            // because this board really can score -- see the gate above -- and it is not
            // silence because "two of your three cameras are not contributing" is the
            // sentence that gets a cable looked at before the evening rather than after.
            //
            // #1348: both thresholds, each against the population it is really measured
            // against -- the cameras that have a frame AND a board. The line used to name
            // one threshold against the ANSWERING count, which on a board with a silent
            // camera and a blind one was a ratio between two different populations, and
            // it said nothing at all about the vote, which is the arithmetic that stops a
            // degraded board scoring first.
            if (seeing < camera_slots || answering < camera_slots)
            {
                log_warning("Scoring on " + scoring_with + ", not on all " + to_string(camera_slots) +
                            "; " + to_string(voting) + " of them have both a frame and a fitted board, "
                            "a dart event needs a spike on at least " +
                            to_string(motion_processing::MotionParams().min_cameras_for_event) +
                            " of those and moving the board takes " +
                            to_string(dart_processing::stateVoteQuorum(voting)) + " of them");
            }

            // #1372: the file is written by the start that measured it and by no other.
            // A cached start writing itself back would restamp geometry it never took --
            // and, since the loop above may have set `sees_board` false on a camera that
            // was merely quiet tonight, would write that camera off in the file too.
            if (!from_cache)
            {
                // Save calibration for future use
                if (cache::geometry::save(calibrations))
                {
                    log_debug("Saved calibration");
                }

                // Save background frames for dart detection
                if (cache::geometry::saveBackgroundFrames(background_frames))
                {
                    log_debug("Saved background frames");
                }

                // #1363: after the save, so the cache keeps pure measurement and every
                // start re-applies the operator's statement from configuration. The cached
                // branch applied them before this gate, off the same configuration; the
                // anchors decide orientation and no part of the census above.
                applyConfiguredAnchors();
            }

            // #1449: how many of these cameras can be READ for a wedge, said HERE --
            // after applyConfiguredAnchors on both paths, which is the first moment the
            // answer is final, and before anything has been scored.
            //
            // Until this line the answer first reached a log per dart, from
            // score_processing's "BOARD: wedge by default", AFTER that dart had been
            // published. Start is when an operator can still act on it: delete cache/,
            // aim a camera, or set OD_CAMERA_WEDGES. That is the whole change -- the
            // board is admitted exactly as before, and nothing here touches `calibrated`.
            //
            // It reads the calibrations rather than a count kept beside them for the
            // reason geometryBreach() rebuilds its fingerprint every cycle: there is no
            // second copy that could agree with itself while disagreeing with the board.
            vector<orientation_processing::OrientationData> orientations;
            for (const auto &calibration : calibrations)
            {
                orientations.push_back(calibration.orientation);
            }
            const int readable = orientation_processing::camerasWhoseWedgeCanBeRead(orientations);
            const string each_camera_reads = orientation_processing::namingEachCamera(orientations);

            log_info("ORIENTATION: " + to_string(readable) + " of " + to_string(camera_slots) +
                     " cameras can be read for a wedge. " + each_camera_reads);

            // #1338's shape, and its reasoning transfers exactly: a WARN rather than an
            // ERROR because this board really can score -- an unanchored camera is a
            // LEGAL state (#1363), and refusing it would make the rig OD_CAMERA_WEDGES
            // was written for unusable. Not silence, because "no camera can tell where
            // the 20 is, so every dart will publish as an asserted 20" is the sentence
            // that gets the anchor stated before the evening rather than after.
            //
            // NONE, not "fewer than all": a board where SOME cameras are readable is the
            // ordinary case and not the alarming one, which is #1363's point. Warning
            // about it would train an operator to ignore the line that matters.
            //
            // It repeats the per-camera naming rather than leaning on the INFO above,
            // because #882's rule is that a decision must not live four hundred lines --
            // or one severity filter -- away from where it is read. An operator watching
            // WARN and ERROR alone sees this whole sentence or none of it.
            if (readable == 0 && camera_slots > 0)
            {
                log_warning("No camera on this board can be read for a wedge, so every dart will "
                            "publish as an asserted 20 whatever wedge it really landed in -- the "
                            "ring and the radius are measured, the number is not. " +
                            each_camera_reads +
                            ". Set OD_CAMERA_WEDGES to the wedge number at each camera's image "
                            "south, read off the setup view once, to state the anchor this board "
                            "cannot measure.");
            }

            // #1501: and the board itself, said once, in the same place and for the same
            // reason -- every anchor is final and nothing is scored yet. One supported board
            // (the Winmau Blade 6); an unrecognised one is a WARNING naming OD_CAMERA_WEDGES.
            // Announce-only: it reads `orientations` and decides nothing.
            //
            // #1676: forced to the Blade 6 by default; OD_BOARD=auto is the pin that
            // restores the measured verdict, and says itself so a run under it cannot be
            // read as the default's (#1631's shape).
            if (!orientation_processing::boardIsForcedBlade6())
            {
                log_warning("OD_BOARD=auto is set: the board is MEASURED rather than taken as the " +
                            string(board_recognition::kSupportedBoard) +
                            ", so a camera whose clip-wire finder reports four clips is anchored "
                            "by them even where its printed numbers disagree -- the default "
                            "before #1676, kept as a pin");
            }
            else if (!orientation_processing::unknownBoardSetting().empty())
            {
                log_warning("OD_BOARD=" + orientation_processing::unknownBoardSetting() +
                            " is not a setting this build knows (\"auto\" is the pin); the "
                            "board is taken as the " + string(board_recognition::kSupportedBoard) +
                            ", the default");
            }
            const board_recognition::Recognition recognition = board_recognition::recognise(
                orientations, !number_anchor::notAsked(), number_anchor::minimumSeparation(),
                orientation_processing::boardIsForcedBlade6());
            if (recognition.warn)
            {
                log_warning(recognition.sentence);
            }
            else
            {
                log_info(recognition.sentence);
            }

            // #1451: #1449's census one field over, said in the same place and for the
            // same reason -- after applyConfiguredAnchors on both paths, before anything
            // has been scored, and reading `calibrations` rather than a count kept beside
            // them so there is no second copy that can agree with itself while disagreeing
            // with the board.
            //
            // WHAT IS DIFFERENT, AND IT IS WHY THIS ONE IS WORSE. #1449's unreadable
            // camera still scored, wrongly, as #1346's asserted 20. A camera this census
            // counts out contributes NOTHING: `scorePoint` returns the default PointScore
            // whose `score` is "MISS", `may_vote` is therefore false, and the camera is
            // absent from `chooseScore`. A three-camera board silently becomes a
            // two-camera board and goes on reporting 3 of 3; a board with none of them
            // publishes every dart as a MISS.
            //
            // It counts with `aDartIsScoredFrom`, which is BOTH of `processScore`'s
            // conditions -- the camera is looking at the dartboard AND `scorePoint`'s own
            // guard admits it. Neither half alone is the question. `sees_board` alone is
            // the census that was already here and is the reason this was invisible; the
            // guard alone would count a cached camera that produced no frame this start
            // (#1372 clears its `sees_board` and leaves its ring), which is this same
            // defect one field further on. The two halves agree on a freshly calibrated
            // camera and part company on a cached one -- exactly the board this issue is
            // about, and the reason the census must ask the conjunction.
            const int scorable = score_processing::camerasThatCanScoreAPoint(calibrations);
            string each_camera_scores;
            {
                // #1748: and, APPENDED to a scorable camera's clause, the board fit --
                // the solver's own admission (entry_intersection::constraintFrom places
                // nothing from a camera whose fit is not geometryAccepted). Live
                // 2026-10-08 camera 1 had a fitted ring, a whole wire ring and a plane
                // built 1.589x too large, and this line said nothing about it. The count
                // and the leading words are #1451's unchanged: the string vote (the
                // DEGRADED fallback) still scores from such a camera, and that is the
                // admission `aDartIsScoredFrom` counts; only the solver refuses it. The
                // fit is pure over the calibration and refit per dart anyway
                // (score_processing), so it is read here the same way.
                const board_model::BoardProfile profile =
                    board_model::profileFromSpec(perspective_processing::DartboardSpec());
                for (size_t i = 0; i < calibrations.size(); i++)
                {
                    each_camera_scores += each_camera_scores.empty() ? "" : "; ";
                    each_camera_scores += "camera " + to_string(i + 1) + ": " +
                                          score_processing::howItScores(calibrations[i]);
                    if (!score_processing::aDartIsScoredFrom(calibrations[i]))
                    {
                        continue;
                    }
                    const board_model::BoardFit fit = board_model::fitBoardToCamera(
                        profile, calibrations[i], wire_processing::conicOfDoublesFor(calibrations[i]));
                    if (fit.planeBuilt && !fit.geometryAccepted)
                    {
                        const size_t why = fit.story.find("REJECTED: ");
                        each_camera_scores += "; its board fit is REJECTED (" +
                                              (why == string::npos ? fit.story : fit.story.substr(why + 10)) +
                                              "), so the solver places nothing it saw on the board and a dart "
                                              "is scored from it only by the vote (#1748)";
                    }
                }
            }

            log_info("SCORING: " + to_string(scorable) + " of " + to_string(camera_slots) +
                     " cameras can be scored from. " + each_camera_scores);

            // #1338's shape and #1449's threshold, for #1449's reason: NONE, not "fewer
            // than all". A board scoring on two of three cameras is degraded and not
            // broken, and warning about it every night is how an operator is trained to
            // ignore the line that matters. Zero is the one that cannot be lived with --
            // that board publishes a MISS for every dart thrown at it.
            //
            // `calibrated` is deliberately untouched, which is a judgement and not an
            // oversight. The count this census takes is a THIRD population (ADR-0081 §2):
            // `voting` is cameras that can vote on what is ON the board, and a camera with
            // a fitted ring but a broken wire ring really can still do that -- it spikes,
            // it sees a dart appear and be taken out. Folding this question into `voting`
            // would make `whyNoStateChangeIsPossible` say something false about it. A
            // board that can see a dart and cannot number it is worth refusing, and that
            // refusal belongs in its own gate with its own measurement behind it.
            //
            // The per-camera naming is repeated inside the WARN rather than left to the
            // INFO above, because #882's rule is that a decision must not live one
            // severity filter away from where it is read (#1449).
            if (scorable == 0 && camera_slots > 0)
            {
                log_warning("No camera on this board can be scored from, so every dart thrown at "
                            "it will be seen and published as a MISS -- the board will look alive "
                            "and score nothing. " +
                            each_camera_scores +
                            ". Delete cache/ to measure this board again; a camera that is looking "
                            "at the dartboard and still cannot be scored from came off a cache "
                            "written by an older binary.");
            }

            initialized = true;
            calibrated = true;
        }
        else if (seeing == 0)
        {
            // #1389: `seeing == 0` rather than `seeing < cameras_that_must_see`, and the
            // change is forced rather than cosmetic. With the floor at two, one camera
            // looking at the dartboard would have been refused HERE, by a sentence saying
            // "none of the 3 cameras is looking at a dartboard" -- which would be a false
            // statement about a board with one good camera. This branch keeps the case it
            // was written for; a board that has SOME sight and not enough of it is
            // refused below, where the shortfall can be counted and every camera named.
            // #1318: not "the calibration failed" any more -- every camera was
            // calibrated and every one of them was refused, each on its own line above.
            const string none_named = camera_quorum::namingEachCamera(why_each_camera);
            // #1372's opening, #1389's naming: the two are about different halves of the
            // same sentence. Where the numbers came from is #1372's subject, and which
            // camera failed on what is #1389's, so the refusal carries both.
            log_error(refusal_opening + "none of the " + to_string((int)calibrations.size()) +
                      " cameras is looking at a dartboard. " + none_named);
            // #1321's sentence, in case the per-camera refusals above recorded nothing
            // -- they will have, unless every camera produced no frame at all. #1389
            // carries the reasons into the fault detail too, so the vigil's BOARD FAULTED
            // line says which camera failed on what rather than only how many did.
            board_sight::recordFault("none of the " + to_string((int)calibrations.size()) +
                                     " cameras is looking at a dartboard. " + none_named);
            initialized = false;
            calibrated = false;
        }
        else
        {
            // #1338: the cameras that answered are looking at the dartboard and there are
            // not enough of them for a dart event to be formed at all. This is the state
            // the issue was filed about, and the difference from the branch above is the
            // whole point of the two being separate branches: nothing is wrong with the
            // aim or the lighting, and telling somebody to go and look at where a camera
            // is pointed would send them to the wrong end of the room. The remedy is the
            // cable, the hub or the bandwidth.
            // #1348: two arithmetics, one branch, and the first non-empty one is the
            // reason. A board short of the event quorum is short of the vote's too --
            // they are counted off the same population -- so ordering them is a choice
            // about which sentence reads first, and the earlier stage's does.
            // #1348: two arithmetics, one branch, and the first non-empty one is the
            // reason. #1389 added a third and reordered them, and the reorder has a
            // reason rather than a preference. Before #1389 the two thresholds were
            // different numbers (1 and 2), so on a one-camera board only the vote's
            // sentence fired and the order never arose. They are now ONE number against
            // ONE population, so on every board short of the floor all of them fire at
            // once -- and then the choice is purely which sentence tells the reader more.
            // The vote's names both consequences, a dart that cannot be called AND a
            // takeout that cannot be seen; the motion stage's names one. #1348's rule was
            // "the earlier stage's reads first" and its own reason was that the stages
            // were different tests; they are not any more.
            //
            // `no_event_possible` still wins where it is the three-slot fact, because on
            // a board that is not three slots the vote's sentence is empty.
            const string &why = !no_state_change_possible.empty() ? no_state_change_possible
                                : !no_event_possible.empty()      ? no_event_possible
                                                                  : too_few_see;
            // ADR-0081 §3: the count is the less useful half. Every camera is named with
            // its own board_look reason on the same line, so the refusal sends somebody
            // to the USB bus or to the aim rather than to a ratio.
            const string named = camera_quorum::namingEachCamera(why_each_camera);
            // #1372's opening again. `recordFault` is deliberately NOT given it: the
            // reason a board cannot score is a fact about the board, not about whether
            // its numbers came out of cache/, so BOARD FAULTED reads identically on both
            // paths. #1389's per-camera naming does go into the fault detail, because
            // that IS a fact about the board.
            log_error(refusal_opening + why + ". " + named);
            board_sight::recordFault(why + ". " + named);
            initialized = false;
            calibrated = false;
        }
    }
    else
    {
        log_error("No initial frames captured for calibration");
        board_sight::recordFault("no camera produced a frame to calibrate on");
        initialized = false;
        calibrated = false;
    }

    // #1388: the geometry, sealed at the one moment this board is allowed to decide what
    // its geometry is. It is taken here rather than in the success branch above so that
    // it covers every path initialize can leave by -- fresh calibration, cached
    // calibration, and the three failures, which seal the empty geometry they are going
    // to fault on. A board that seals nothing is a board that could not be shown to have
    // adopted anything later, which is the one outcome this must not have.
    // turnaus#2096: what kind of calibration this start made and why each camera that failed
    // did, for the heartbeat. Read here because every path initialize leaves by passes this
    // line, and only now is each camera's slot final -- after #1445's looks and whatever
    // rescued a camera. calibration_reason.hpp holds the mapping from the refusal each camera
    // recorded first; a camera that calibrated in the end has not failed.
    {
        const size_t slots = std::max(calibrations.size(), initial_frames.size());
        vector<calibration_reason::Slot> each(slots);
        for (size_t i = 0; i < slots; i++)
        {
            const bool framed = i < initial_frames.size() && !initial_frames[i].empty();
            if (i < calibrations.size())
            {
                each[i].calibrated = calibrations[i].sees_board;
                each[i].no_frame = !framed ||
                                   board_look::verdict(calibrations[i].look) == board_look::Refused::NoFrame;
            }
            else
            {
                each[i].no_frame = true;
            }
        }
        vector<beat_body::CameraFailure> failed;
        string said;
        for (const calibration_reason::Failure &f :
             calibration_reason::failures(each, board_sight::cameraFaults()))
        {
            failed.push_back({f.camera, calibration_reason::word(f.reason)});
            said += (said.empty() ? "" : ", ") + string("camera ") + to_string(f.camera) + " " +
                    calibration_reason::word(f.reason);
        }
        const string kind = from_cache ? "REUSED" : "MEASURED";
        start_report::calibrationWas(kind, failed);
        log_info("CALIBRATION " + kind + ": " + (said.empty() ? string("every camera calibrated") : "failed: " + said) +
                 " -- the reason is the first refusal each camera recorded (turnaus#2096)");
    }

    sealed_geometry = geometry_agreement::fingerprint(calibrations);
    log_info("GEOMETRY SEALED: " + sealed_geometry);

    // turnaus#2094: after the seal and on its way out, so this start is as long as it was.
    if (!from_cache)
    {
        startGreyCheck();
    }

    return initialized;
}

GeometryDetector::~GeometryDetector()
{
    grey_check_stop = true;
    if (grey_check_thread.joinable())
    {
        grey_check_thread.join();
    }
}

void GeometryDetector::startGreyCheck()
{
    if (!grey_check::asked() || grey_fit::asked() == grey_fit::Mode::Always || grey_check_thread.joinable())
    {
        return;
    }

    // Copies: the thread reads nothing this detector goes on to hold or change. The bull is
    // the one the board plane is built through, the ring the doubles ring scoring reads.
    struct Job
    {
        int camera;
        Mat picture;
        Point2d bull;
        RotatedRect doubles;
    };
    vector<Job> jobs;
    string named;
    for (size_t i = 0; i < calibrations.size() && i < colour_pictures.size(); i++)
    {
        if (!calibrations[i].sees_board || colour_pictures[i].empty())
        {
            continue;
        }
        const Point2f bull = geometry_calibration::planeBullOf(calibrations[i]);
        jobs.push_back({(int)i, colour_pictures[i].clone(), Point2d(bull.x, bull.y),
                        calibrations[i].ellipses.outerDoubleEllipse});
        named += (named.empty() ? "" : ", ") + to_string(i + 1);
    }
    colour_pictures.clear();
    if (jobs.empty())
    {
        return;
    }

    log_info("GREY CHECK: camera(s) " + named + ", calibrated by colour, are fitted again with the "
             "black-and-white fit in the background, one at a time at the lowest priority; scoring "
             "does not wait for it and the board scores with the colour calibration (turnaus#2094) "
             "[OD_GREY_CHECK=off]");
    std::atomic<bool> *stop = &grey_check_stop;
    grey_check_thread = std::thread(
        [jobs, stop]
        {
            background_priority::lowerThisThread();
            for (size_t n = 0; n < jobs.size(); n++)
            {
                const grey_fit::Fit fit = stop->load() ? grey_fit::Fit() : grey_fit::fitBoard(jobs[n].picture, stop);
                if (stop->load() || fit.stopped)
                {
                    string left;
                    for (size_t m = n; m < jobs.size(); m++)
                    {
                        left += (left.empty() ? "" : ", ") + to_string(jobs[m].camera + 1);
                    }
                    log_info("GREY CHECK: the board stopped before camera(s) " + left +
                             " were checked; nothing is said about them (turnaus#2094)");
                    return;
                }
                log_info(grey_check::sentence(jobs[n].camera + 1,
                                              grey_check::compare(jobs[n].bull, jobs[n].doubles, fit), fit));
            }
        });
}

/**
 * #1388: whether this detector is still scoring with the geometry it sealed.
 *
 * Asked once per scoring cycle by Scorer's loop, which is the only place that can act on
 * the answer. Rebuilding the line every cycle rather than caching a hash is deliberate
 * and it is not a measurable cost: it is a few dozen numbers formatted for three cameras,
 * against three frames of video decoded, differenced and scored in the same cycle. What
 * it buys is that the check reads the LIVE calibrations every time, so there is no second
 * copy of the geometry that could be updated in step with the first and agree with it.
 */
string GeometryDetector::geometryBreach() const
{
    if (sealed_geometry.empty())
    {
        // initialize() has not finished. There is nothing to have departed from.
        return "";
    }
    const string now = geometry_agreement::fingerprint(calibrations);
    if (now == sealed_geometry)
    {
        return "";
    }
    return "the geometry this board is scoring with is not the geometry it calibrated. "
           "It calibrated on [" +
           sealed_geometry + "] and it is now holding [" + now + "]";
}

/**
 * #899: the board is asked whether it is still looking at what it calibrated on.
 *
 * Called by Scorer after a sight loss has been survived and the cameras have been
 * reopened, on a fresh average of frames. What comes back is a verdict and the numbers it
 * was reached by; `calibrations` is not touched, and the board goes on scoring with the
 * geometry it earned at start or it stops scoring at all.
 *
 * #1388: "`calibrations` is not touched" is now enforced rather than stated. The fresh
 * calibration below is a local, it is read by `measure` and it goes out of scope; the
 * seal taken at the end of `initialize` is what makes that a fact a test can fail on
 * instead of a sentence in a comment. See `geometryBreach` and ADR-0080 §2.
 *
 * WHICH CAMERAS ARE ASKED. Only the ones that were scoring: #1318 lets a camera that is
 * not looking at a dartboard abstain for the life of the run, and a slot that abstained
 * has no held geometry to compare a fresh picture against. A camera that has not come
 * back yet -- an empty frame in its slot -- abstains here too, because "this camera is
 * still missing" is a fact about the recovery and not about whether the board moved.
 *
 * WHAT IT TAKES TO SAY `Unchanged`. One camera that was scoring, is back, still sees a
 * dartboard, and agrees. That is #1318's `cameras_that_must_see = 1` read forward rather
 * than a second, stricter quorum invented here: a board that can score on one camera can
 * be vouched for by one camera. The refusal is the other quantifier on purpose -- ANY
 * camera that disagrees is a `Moved`, and it returns on the first one, because one
 * camera that has been shifted is enough to put a dart in the wrong wedge.
 */
GeometryReview GeometryDetector::reviewGeometry(const vector<camera::Frame> &frames)
{
    const vector<Mat> images = camera::images(frames);
    const geometry_agreement::Limits limits;

    int witnesses = 0;
    int still_missing = 0;
    int no_longer_sees = 0;
    string last_account;

    for (size_t i = 0; i < calibrations.size(); i++)
    {
        if (!calibrations[i].sees_board)
        {
            // #1318: this camera was not scoring, so there is nothing it can vouch for.
            continue;
        }
        if (i >= images.size() || images[i].empty())
        {
            still_missing++;
            continue;
        }

        DartboardCalibration fresh = geometry_calibration::calibrateSingleCamera(images[i], (int)i, false);
        if (!fresh.sees_board)
        {
            // The camera is answering and there is no dartboard in the picture. That is
            // not agreement and it is not a measured move either; it is a camera that
            // cannot be used as a witness, and it is said by name because a lens that
            // somebody has turned to face the room looks exactly like this.
            no_longer_sees++;
            log_warning("GEOMETRY REVIEW: camera " + to_string(i + 1) +
                        " is answering but no longer sees a dartboard - " +
                        board_look::refusal(fresh.look));
            continue;
        }

        const geometry_agreement::Movement movement =
            geometry_agreement::measure(calibrations[i], fresh);
        const string account = geometry_agreement::account((int)i, movement, limits);

        if (geometry_agreement::hasMoved(movement, limits))
        {
            log_error("GEOMETRY REVIEW: " + account);
            return GeometryReview{GeometryReview::Verdict::Moved, account};
        }

        log_info("GEOMETRY REVIEW: " + account);
        witnesses++;
        last_account = account;
    }

    if (witnesses == 0)
    {
        return GeometryReview{GeometryReview::Verdict::Unreadable,
                              "no camera that was scoring can vouch for the board yet (" +
                                  to_string(still_missing) + " still not answering, " +
                                  to_string(no_longer_sees) + " answering without a dartboard in the picture)"};
    }

    return GeometryReview{GeometryReview::Verdict::Unchanged,
                          to_string(witnesses) + " of " + to_string((int)calibrations.size()) +
                              " cameras vouch for the board being where it was, the last of them " +
                              last_account};
}

// ---- turnaus#1995: a kept window, closed again by this binary ----------------------------
//
// `opendartboard --replay-windows <directory>` and nothing else reaches this: no camera is
// opened, nothing is calibrated, no socket is bound and nothing is posted. For every account
// OD_KEEP_WINDOWS wrote under <directory> (turnaus#1991), in the order the darts were
// published, the window is closed again by dart_processing::closeKeptWindow -- the seat --
// and scored by score_processing::processScore through the calibration that start kept,
// with OD_CAMERA_WEDGES applied to it as a start applies it (after the file was written).
// One line a dart on stdout, plain, in the shape testers/i1991_grade.py --replay reads:
//
//   I1991 REPLAY ref=<reference> sector=<..|-> path=<geometry|vote|refused> cameras=<1,2,3|->
//                reason=<slug|-> window=<n> state=<before>><after> radius=<..|none>
//                angle=<..|none> cannot=<token,token,...>
//
// `cannot` is what THIS dart's replay did not have, said on every line because a reader of
// one line has not read the top of the file:
//
//   reversion-clock      last_reversion_clean_ms is a reading of the motion clock and is not
//                        kept; the replay holds "no END yet", so OD_BODY_WINDOW's too-soon
//                        clause never holds a replayed dart
//   before-close         the motion event, the frames the average was taken of and the
//                        exposure: the replay starts at the settled picture
//   unpublished-windows  a window that called no dart has no account. What it left behind
//                        (a held re-base, #1690; a CLEAN adoption) is in the NEXT account's
//                        references, so that dart replays; the window itself cannot be asked
//   derived-anchor:N     camera N cannot read its wedge from its own calibration, so the
//                        scorer leans on the anchor it derived from EARLIER darts (#1486) --
//                        a static of score_processing.cpp that no account holds. The replay
//                        derives it again from the darts replayed before this one, which is
//                        the same only if the directory starts where the session did
//   board:N              the account's fitted board for camera N is not the one the kept
//                        calibration gives (a start under --reuse-calibration that set a
//                        quiet camera aside): the window is closed on the account's board,
//                        the scorer reads the calibration's
//   switches:A+B         OD_ switches the board ran under that this process does not, or
//                        the reverse. They are read once a process, so the caller sets them
//   reread-hold          the board ran OD_REREAD_HOLD=on; its memory is a clock and the
//                        replay applies no hold
//
// Returns 0 when every account was read and closed (whatever it read), 1 when any was
// refused, 2 when the directory holds none.
static string replaySector(const string &score)
{
    // TurnausClient::postableSector's three translations, so a line reads as the push did.
    return score == "MISS" ? "None" : score == "BULL" ? "Bull" : score == "OUTER" ? "25" : score;
}

int GeometryDetector::replayKeptWindows(const string &directory)
{
    const vector<string> files = window_replay::accountsIn(directory);
    printf("I1991 REPLAY-OF %s accounts=%zu calibration_record_bytes=%zu (this build's DartboardCalibration)\n",
           directory.c_str(), files.size(), sizeof(DartboardCalibration));
    printf("I1991 REPLAY-CANNOT every line: reversion-clock (last_reversion_clean_ms is a clock), before-close "
           "(motion, the window's frames, exposure), unpublished-windows (a window that called no dart has no account)\n");
    if (files.empty())
    {
        printf("I1991 REPLAY-SUMMARY accounts=0: nothing under %s/darts\n", directory.c_str());
        fflush(stdout);
        return 2;
    }

    // The switches this process does not share with the board that kept a dart. The three
    // that name the keeping itself and the run's length decide nothing in a window's close.
    const map<string, string> mine = window_keep::switches();
    const auto ignored = [](const string &name)
    {
        return name == "OD_KEEP_WINDOWS" || name == "OD_KEEP_WINDOWS_MB" || name == "OD_MAX_CYCLES";
    };

    string calibration_held; // the kept calibration `calibrations` was read from
    string calibration_refusal;
    int replayed = 0, refused = 0;
    for (const string &file : files)
    {
        window_replay::Account account = window_replay::readAccount(directory, file);
        string reason = account.refusal_slug;
        string why = account.refusal;

        if (reason.empty() && (account.calibration != calibration_held || calibration_held.empty()))
        {
            window_replay::KeptCalibration kept = window_replay::readCalibration(directory, account.calibration);
            calibration_held = account.calibration;
            calibration_refusal = kept.refusal;
            calibrations = kept.cameras;
            if (calibration_refusal.empty())
            {
                printf("I1991 REPLAY-CALIBRATION %s cameras=%zu records=%s\n", account.calibration.c_str(),
                       calibrations.size(),
                       kept.legacy_records ? "before-the-ring-refit (turnaus#1997: read without that tail, as utils/cache.hpp reads them)"
                                           : "this-build's");
                applyConfiguredAnchors(); // #1363: stated in configuration, never in the file
            }
            else
            {
                printf("I1991 REPLAY-REFUSED calibration=%s %s (turnaus#1995)\n",
                       account.calibration.empty() ? "-" : account.calibration.c_str(), calibration_refusal.c_str());
            }
        }
        if (reason.empty() && !calibration_refusal.empty())
        {
            reason = "calibration-refused";
            why = calibration_refusal;
        }
        if (reason.empty() && calibrations.size() != account.window.cameras.size())
        {
            reason = "calibration-cameras";
            why = "the kept calibration holds " + to_string(calibrations.size()) + " cameras and the account " +
                  to_string(account.window.cameras.size());
        }

        string cannot = "reversion-clock,before-close,unpublished-windows";
        string sector = "-", path = "refused", cameras = "-", state = "-", radius = "none", angle = "none";
        if (reason.empty())
        {
            vector<motion_processing::BoardExtent> boards(account.window.cameras.size());
            vector<Mat> backgrounds(account.window.cameras.size());
            for (size_t i = 0; i < boards.size(); i++)
            {
                const window_keep::Camera &k = account.window.cameras[i];
                boards[i].known = k.board_known;
                boards[i].edge = k.board;
                const bool calibrated_known = calibrations[i].sees_board && calibrations[i].ellipses.hasValidDoubles;
                const RotatedRect &edge = calibrations[i].ellipses.outerDoubleEllipse;
                if (calibrated_known != k.board_known ||
                    (k.board_known && (norm(edge.center - k.board.center) > 0.01 ||
                                       fabs(edge.size.width - k.board.size.width) > 0.01 ||
                                       fabs(edge.size.height - k.board.size.height) > 0.01 ||
                                       fabs(edge.angle - k.board.angle) > 0.01)))
                {
                    cannot += ",board:" + to_string(i + 1);
                }
                if (calibrations[i].sees_board && !orientation_processing::wedgeCanBeRead(calibrations[i].orientation))
                {
                    cannot += ",derived-anchor:" + to_string(i + 1);
                }
                if (!k.clean.empty())
                {
                    cvtColor(k.clean, backgrounds[i], COLOR_GRAY2BGR); // the scorer reads its size
                }
            }
            string differ;
            for (const auto &kv : account.switches)
            {
                const auto it = mine.find(kv.first);
                if (!ignored(kv.first) && (it == mine.end() || it->second != kv.second))
                {
                    differ += (differ.empty() ? "" : "+") + kv.first;
                }
            }
            for (const auto &kv : mine)
            {
                if (!ignored(kv.first) && !account.switches.count(kv.first))
                {
                    differ += (differ.empty() ? "" : "+") + kv.first;
                }
            }
            if (!differ.empty())
            {
                cannot += ",switches:" + differ;
            }
            const auto hold = account.switches.find("OD_REREAD_HOLD");
            if (hold != account.switches.end() && hold->second == "on")
            {
                cannot += ",reread-hold";
            }

            dart_processing::DartStateResult dart = dart_processing::closeKeptWindow(account.window, boards);
            score_processing::agreeInBoardPlane(dart, calibrations); // turnaus#1993
            const score_processing::ScoreResult score =
                score_processing::processScore(backgrounds, dart, calibrations, false);
            state = dart_processing::getDartBoardStateName(dart.previous_state) + ">" +
                    dart_processing::getDartBoardStateName(dart.current_state);
            if (!score.valid)
            {
                reason = "no-dart-called";
            }
            else if (score.score == "END")
            {
                reason = "read-as-takeout";
            }
            else
            {
                sector = replaySector(score.score);
                path = score.from_geometry ? "geometry" : "vote";
                cameras.clear();
                for (int c : score.cameras_used)
                {
                    cameras += (cameras.empty() ? "" : ",") + to_string(c);
                }
                if (cameras.empty())
                {
                    cameras = "-";
                }
                char buf[32];
                if (score.board.has_radius)
                {
                    snprintf(buf, sizeof(buf), "%.4f", score.board.radius);
                    radius = buf;
                }
                if (score.board.has_angle)
                {
                    snprintf(buf, sizeof(buf), "%.4f", score.board.angle);
                    angle = buf;
                }
            }
            replayed++;
        }
        else
        {
            refused++;
            printf("I1991 REPLAY-REFUSED ref=%s %s\n", account.reference.c_str(), why.c_str());
        }
        printf("I1991 REPLAY ref=%s sector=%s path=%s cameras=%s reason=%s window=%ld state=%s radius=%s angle=%s cannot=%s\n",
               account.reference.c_str(), sector.c_str(), path.c_str(), cameras.c_str(),
               reason.empty() ? "-" : reason.c_str(), account.window.window, state.c_str(), radius.c_str(),
               angle.c_str(), cannot.c_str());
        fflush(stdout);
    }
    printf("I1991 REPLAY-SUMMARY accounts=%zu closed=%d refused=%d\n", files.size(), replayed, refused);
    fflush(stdout);
    return refused == 0 ? 0 : 1;
}
