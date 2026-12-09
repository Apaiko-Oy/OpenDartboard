// turnaus#2093: what one camera's calibration reads on one still, under one light.
//
//   i2093_still_check <picture> <camera-index> <light> [x,y]
//
//   light   asis warm verywarm cold pale dim verydim side nocolour -- the nine lights of the
//           trial of 2026-12-09 (~/opendartboard/grey-trial-20261209/vary.cpp), made here
//           from the picture, byte for byte that program's arithmetic and noise seed
//           noboard   the trial's hard.cpp: the board painted over with a dark ellipse
//                     330x215 px about (x, y+55); (x,y) is the bull and is required
//           scrambled the trial's hard.cpp: the picture cut into 80 px tiles and shuffled
//
// It hands the picture to geometry_calibration::calibrateSingleCamera -- the function the
// detector calls on its averaged frame and on every further look -- and, if that refuses, to
// geometry_calibration::rescueWithGreyFit, the call at a camera's final refusal; and prints,
// in one row a harness can read:
//
//   I2093 picture=<name> light=<l> cam=<n> sees=<0|1> bull=(x,y) doubles=<w>x<h> R=<f>
//         wires=<n> wedge20=<i> anchored=<0|1> numbersRead=<0|1> planeBuilt=<0|1>
//         geometryAccepted=<0|1> colourReason=<R|none> reason=<R|none> recorded=<0|1>
//
// turnaus#2096 at the join: `colourReason` is the reason the colour method's refusal recorded
// (board_sight::cameraFaults() read straight after calibrateSingleCamera, mapped by
// calibration_reason), `reason` is what the heartbeat's calibrationFailures would carry for
// this camera once the rescue has had its turn (calibration_reason::failures over the slot as
// geometry_detector.cpp builds it), and `recorded` whether a refusal sentence is still held
// for the camera at the end. none = no entry.
//
// The pipeline's own log lines are on stdout before it, at DEBUG: which method calibrated
// the camera and the fit's match are in those lines, in the detector's own words, and the
// harness reads them there rather than from a second channel.
//
// Measurement only: the assertions are in i2093_inside.sh.

#include <opencv2/opencv.hpp>
#include <cstdio>
#include <cstdlib>
#include <iostream>
#include <string>
#include <vector>

#include "geometry_calibration.hpp"
#include "board_look.hpp"
#include "board_model.hpp"
#include "board_sight.hpp"
#include "calibration_reason.hpp"
#include "wire_processing.hpp"
#include "utils.hpp"

namespace
{
    std::string baseNameOf(const std::string &path)
    {
        const size_t slash = path.find_last_of('/');
        return slash == std::string::npos ? path : path.substr(slash + 1);
    }

    // vary.cpp's light(), unchanged.
    cv::Mat light(const cv::Mat &in, double b, double g, double r, double sat, double gain, double side)
    {
        cv::Mat f;
        in.convertTo(f, CV_32FC3);
        for (int y = 0; y < f.rows; y++)
        {
            for (int x = 0; x < f.cols; x++)
            {
                cv::Vec3f &p = f.at<cv::Vec3f>(y, x);
                const float m = 0.114f * p[0] + 0.587f * p[1] + 0.299f * p[2];
                const double s = gain * (1 - side * (double)x / f.cols);
                const double k[3] = {b, g, r};
                for (int c = 0; c < 3; c++)
                {
                    p[c] = (float)((m + sat * (p[c] - m)) * k[c] * s);
                }
            }
        }
        cv::Mat noise(f.size(), CV_32FC3);
        cv::theRNG().state = 2003;
        cv::randn(noise, 0, 2);
        f += noise;
        cv::Mat out;
        f.convertTo(out, CV_8UC3);
        return out;
    }

    bool lit(const cv::Mat &i, const std::string &name, const cv::Point &bull, cv::Mat &out)
    {
        if (name == "asis") out = i.clone();
        else if (name == "warm") out = light(i, 0.75, 0.95, 1.15, 1, 1, 0);
        else if (name == "verywarm") out = light(i, 0.50, 0.85, 1.20, 1, 1, 0);
        else if (name == "cold") out = light(i, 1.20, 1.0, 0.75, 1, 1, 0);
        else if (name == "pale") out = light(i, 1, 1, 1, 0.5, 1, 0);
        else if (name == "dim") out = light(i, 1, 1, 1, 1, 0.5, 0);
        else if (name == "verydim") out = light(i, 1, 1, 1, 1, 0.25, 0);
        else if (name == "side") out = light(i, 1, 1, 1, 1, 1, 0.75);
        else if (name == "nocolour") out = light(i, 1, 1, 1, 0, 1, 0);
        else if (name == "noboard")
        {
            out = i.clone();
            cv::ellipse(out, cv::Point(bull.x, bull.y + 55), cv::Size(330, 215), 0, 0, 360, cv::Scalar(25, 25, 25), -1);
        }
        else if (name == "scrambled")
        {
            out = i.clone();
            for (int y = 0; y + 80 <= i.rows; y += 80)
            {
                for (int x = 0; x + 80 <= i.cols; x += 80)
                {
                    const int a = (x * 7 + y * 13) % i.cols / 80 * 80, c = (x * 3 + y * 11) % i.rows / 80 * 80;
                    if (a + 80 <= i.cols && c + 80 <= i.rows)
                    {
                        i(cv::Rect(a, c, 80, 80)).copyTo(out(cv::Rect(x, y, 80, 80)));
                    }
                }
            }
        }
        else return false;
        return true;
    }
}

int main(int argc, char **argv)
{
    if (argc < 4)
    {
        std::cerr << "usage: i2093_still_check <picture> <camera-index> <light> [x,y]" << std::endl;
        return 2;
    }
    const std::string picture = argv[1];
    const int cameraIndex = atoi(argv[2]);
    const std::string lightName = argv[3];
    cv::Point bull(0, 0);
    if (argc > 4)
    {
        sscanf(argv[4], "%d,%d", &bull.x, &bull.y);
    }

    logging::setLogLevel(logging::LogLevel::DEBUG);

    const cv::Mat still = cv::imread(picture, cv::IMREAD_COLOR);
    if (still.empty())
    {
        std::cerr << "cannot read " << picture << std::endl;
        return 2;
    }
    cv::Mat frame;
    if (!lit(still, lightName, bull, frame))
    {
        std::cerr << "no light called " << lightName << std::endl;
        return 2;
    }

    // What the detector does with one camera: the colour method on the picture, and, where it
    // refuses, the one call at the final refusal (a still has no further looks to give, so
    // this picture stands for the last of them).
    DartboardCalibration calib = geometry_calibration::calibrateSingleCamera(frame, cameraIndex, false);
    const auto colourSaid = board_sight::cameraFaults().find(cameraIndex);
    const std::string colourReason =
        colourSaid == board_sight::cameraFaults().end()
            ? std::string("none")
            : std::string(calibration_reason::word(calibration_reason::ofRefusal(colourSaid->second)));
    if (!calib.sees_board)
    {
        geometry_calibration::rescueWithGreyFit(frame, cameraIndex, calib);
    }

    const board_model::BoardProfile profile = board_model::profileFromSpec(perspective_processing::DartboardSpec());
    const board_model::BoardFit fit =
        calib.sees_board ? board_model::fitBoardToCamera(profile, calib, wire_processing::conicOfDoublesFor(calib))
                         : board_model::BoardFit();

    // The slot as geometry_detector.cpp builds it for the heartbeat (turnaus#2096), for this
    // one camera: the frame is not empty, so it is NoFrame only by board_look's verdict.
    std::vector<calibration_reason::Slot> slots(cameraIndex + 1);
    for (calibration_reason::Slot &other : slots)
    {
        other.calibrated = true; // the cameras this still does not stand for are not asked about
    }
    slots[cameraIndex].calibrated = calib.sees_board;
    slots[cameraIndex].no_frame = board_look::verdict(calib.look) == board_look::Refused::NoFrame;
    std::string reason = "none";
    for (const calibration_reason::Failure &f : calibration_reason::failures(slots, board_sight::cameraFaults()))
    {
        reason = calibration_reason::word(f.reason);
    }
    const bool recorded = board_sight::cameraFaults().count(cameraIndex) > 0;

    printf("I2093 picture=%s light=%s cam=%d sees=%d bull=(%d,%d) doubles=%dx%d R=%.6f wires=%d wedge20=%d "
           "anchored=%d numbersRead=%d planeBuilt=%d geometryAccepted=%d colourReason=%s reason=%s recorded=%d\n",
           baseNameOf(picture).c_str(), lightName.c_str(), cameraIndex + 1, calib.sees_board ? 1 : 0,
           calib.bullCenter.x, calib.bullCenter.y, (int)lround(calib.ellipses.outerDoubleEllipse.size.width),
           (int)lround(calib.ellipses.outerDoubleEllipse.size.height), calib.wires.fit_coherence,
           calib.wires.wiresDetected, calib.orientation.wedge20WireIndex, calib.orientation.anchored ? 1 : 0,
           calib.orientation.numbersRead ? 1 : 0, fit.planeBuilt ? 1 : 0, fit.geometryAccepted ? 1 : 0,
           colourReason.c_str(), reason.c_str(), recorded ? 1 : 0);
    return 0;
}
