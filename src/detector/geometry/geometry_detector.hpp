#pragma once

#include <opencv2/opencv.hpp>
#include <atomic>
#include <functional>
#include <thread>
#include <vector>
#include "../detector_interface.hpp"
#include "calibration/geometry_calibration.hpp"
#include "calibration/geometry_agreement.hpp"
#include "detection/motion_processing.hpp"
#include "streamer.hpp"

using namespace cv;
using namespace std;

class GeometryDetector : public DetectorInterface
{
public:
    GeometryDetector(bool debug_mode, int target_width, int target_height, int target_fps);
    // turnaus#2094: stops the black-and-white check if it is still running, and waits for it.
    virtual ~GeometryDetector();

    virtual bool initialize(const vector<camera::Frame> &calibration_frames, double capture_fps) override;
    virtual bool isInitialized() const override { return initialized; }

    // Process method that handles motion + detection
    virtual DetectorResult process(const vector<camera::Frame> &frames) override;

    // #899: look again at the cameras that are back and say whether the calibration this
    // detector holds is still true of them. It does not replace `calibrations`, by
    // design -- geometry_agreement.hpp holds the argument.
    virtual GeometryReview reviewGeometry(const vector<camera::Frame> &frames) override;

    // #1338: the census this detector decided, for whoever has to print it.
    virtual string scoringWith() const override { return scoring_with; }

    // turnaus#1929: the line `initialize` sealed, for the recalibration's BEFORE and AFTER.
    virtual string heldGeometry() const override { return sealed_geometry; }

    // #1445: where another look comes from, for a camera the averaged frame refused.
    // Held, not called, until `initialize` has been through its first pass -- and never
    // called at all once the geometry is sealed. See `lookAgainAtRefusedCameras`.
    virtual void offerFurtherLooks(function<vector<camera::Frame>()> look) override
    {
        further_look = std::move(look);
    }

    // #1388: empty while `calibrations` is still what `initialize` sealed, or the two
    // lines that differ. See detector_interface.hpp for why anything asks.
    virtual string geometryBreach() const override;

    /**
     * turnaus#1995: `--replay-windows <directory>`. Every dart OD_KEEP_WINDOWS kept under
     * the directory is closed again by this binary and scored through the calibration its
     * start kept; one `I1991 REPLAY` line a dart on stdout. No camera, no calibration, no
     * network. geometry_detector.cpp says what a line means and what a replay cannot know.
     */
    int replayKeptWindows(const string &directory);

protected:
    // #1363: apply OD_CAMERA_WEDGES -- the operator's stated orientation anchors -- to
    // the calibrations this start holds. Called on both the fresh and the cached path.
    void applyConfiguredAnchors();

    /**
     * #1445: look again at the cameras this start's averaged frame refused, and fill a
     * slot that is still empty.
     *
     * Called from `initialize`, on the measuring path only, between
     * `calibrateMultipleCameras` and the gate that counts what it produced -- which is to
     * say BEFORE `sealed_geometry` is taken. That position is the whole argument that
     * this is not the adoption ADR-0080 §2 refuses, and it is checked rather than
     * asserted: the function refuses to run at all once the seal exists.
     *
     * IT ONLY EVER FILLS AN EMPTY SLOT. A camera whose `sees_board` is true is not looked
     * at, is not re-read and cannot be overwritten, so the geometry this board ends up
     * sealing contains every measurement the first pass made, unchanged, plus measurements
     * for cameras that had none. A first calibration for a camera that never calibrated is
     * a different act from re-calibrating one that did, and this is where that sentence is
     * enforced rather than promised.
     */
    void lookAgainAtRefusedCameras();

    /**
     * turnaus#2094: each camera the colour method calibrated this start is fitted again by
     * the black-and-white fit, on `colour_pictures`, on `grey_check_thread` at the lowest
     * priority, and one GREY CHECK line says how far apart the two place the board. Called
     * once, after the seal; it reads copies, so nothing it does reaches `calibrations`.
     * Nothing under OD_GREY_CHECK=off, on a cached start or under OD_GREY_FIT=always.
     */
    void startGreyCheck();

    bool initialized;
    bool calibrated;
    bool debug_mode;
    int target_width;
    int target_height;
    int target_fps;
    vector<DartboardCalibration> calibrations;
    vector<Mat> background_frames;

    // #1338: what `initialize` concluded, in the words it concluded it in. Written once,
    // in `initialize`, read by Scorer when it announces the loop -- because that line
    // used to count the camera SOURCES it was given and print the answer as though it
    // were the number of cameras scoring, four lines under a line saying 1 of 3.
    string scoring_with;

    // #1388: `geometry_agreement::fingerprint(calibrations)` as it was at the end of
    // `initialize`, on whichever path initialize took -- fresh or cached. Written once
    // and never again, which is the whole of its value: it is a copy of the geometry
    // made at the one moment the board is allowed to decide what its geometry is, held
    // beside the geometry itself so the two can be asked whether they still agree.
    //
    // Empty means `initialize` has not finished. A detector that never sealed cannot be
    // in breach, because it has not been given anything to depart from.
    string sealed_geometry;

    // #1445: the offer from whoever owns the cameras, or nothing. A detector handed no
    // offer -- every unit test, and any caller that calibrates from a still -- looks once
    // and behaves exactly as it did before this issue.
    function<vector<camera::Frame>()> further_look;

    // #1605: the board's background, re-taken after the looks when they ran past
    // #1445's twelve -- or empty, and then the averaged calibration frames are the
    // background as they always were. See `lookAgainAtRefusedCameras`.
    vector<Mat> background_after_looks;

    // turnaus#2094: the picture each camera was calibrated BY COLOUR from, in its slot -- the
    // averaged frame, or the look it sealed -- and empty for a camera colour did not
    // calibrate (refused, or rescued by the fit). What `startGreyCheck` fits.
    vector<Mat> colour_pictures;
    std::thread grey_check_thread;
    std::atomic<bool> grey_check_stop{false};

    // #1339: each camera's board, in that camera's slot, as the motion stage wants it.
    // Derived from `calibrations` rather than stored beside it, so there is one answer
    // to where a board is and the motion stage cannot drift from the scoring stage.
    vector<motion_processing::BoardExtent> board_extents;

    // Debugging streamers for visual output
#ifdef DEBUG_VIA_VIDEO_INPUT
    unique_ptr<streamer> raw_streamer; // Raw camera feeds
#endif
};