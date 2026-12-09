// turnaus#2092: a board waits for its cameras to settle before it calibrates, held pure on
// synthetic pictures and a synthetic clock (33 ms a frame, the rig's 30 fps).
//
// Each assertion's label is what i2092_check.sh's mutations predict red:
//
//   steady:  a camera whose picture does not change settles on its first full window --
//            15 frames, 495 ms (the clock reads after each frame) -- and the wait ends there
//   ramp:    a camera still brightening (exposure ramping for 2 s) is waited for until the
//            ramp is over and a window of steady frames has followed it
//   colour:  a camera whose brightness holds while its white balance moves (red up, blue
//            down) is waited for too
//   mixed:   one steady camera and one ramping: each is timed on its own, and the wait ends
//            when the slow one has settled
//   limit:   a camera that never steadies hits the limit: not settled, waited == the limit,
//            and the wait does not run past it
//   dark:    a camera that gives no picture is not settled, gave 0 frames, and the wait
//            pauses rather than spins
//   zero:    a limit of 0 reads nothing at all
//   parse:   OD_SETTLE_MS unset is 10000; "0" and "2500" are pins; "abc", "-5" and "10s"
//            are refused and leave the default
//   skip:    --reuse-calibration (with a cache), a video file and OD_SETTLE_MS=0 each say
//            why there is no wait; a live board with the default waits
//   line:    the per-camera line says the time, settled or the limit, and names OD_SETTLE_MS
//
//   compiled by i2092_check.sh against the tree and against mutated scratch copies.

#include <cmath>
#include <iostream>
#include <string>
#include <vector>

#include <opencv2/core.hpp>

#include "camera_settle.hpp"

using namespace camera_settle;

static int failures = 0;

static void say(bool ok, const std::string &what)
{
    std::cout << (ok ? "OK   " : "FAIL ") << what << std::endl;
    if (!ok)
    {
        failures++;
    }
}

static bool contains(const std::string &s, const std::string &needle)
{
    return s.find(needle) != std::string::npos;
}

// A camera, as a function of the frame number: its picture's colour at that frame.
using Camera = std::function<cv::Scalar(int frame)>;

static cv::Mat picture(const cv::Scalar &bgr)
{
    // Small and flat: the mean is what is measured, and a flat picture's mean is exact.
    return cv::Mat(36, 64, CV_8UC3, bgr);
}

struct Rig
{
    std::vector<Camera> cameras;
    int frame = 0;
    long clock = 0;
    int reads = 0;
    int pauses = 0;
};

static std::vector<Outcome> wait(Rig &rig, long limit_ms)
{
    auto read = [&rig]()
    {
        std::vector<cv::Mat> out;
        for (const Camera &c : rig.cameras)
        {
            // The valve: past 2000 reads (66 s) every camera holds still, so a mutation that
            // ignores the limit settles late and is caught, rather than never returning.
            const cv::Scalar s = rig.reads >= 2000 ? cv::Scalar(100, 100, 100) : c(rig.frame);
            out.push_back(s[0] < 0 ? cv::Mat() : picture(s));
        }
        rig.frame++;
        rig.reads++;
        rig.clock += 33;
        return out;
    };
    auto now = [&rig]() { return rig.clock; };
    auto pause = [&rig]()
    {
        rig.pauses++;
        rig.clock += 30;
    };
    return waitForCameras(rig.cameras.size(), read, now, limit_ms, pause);
}

static Camera steadyCamera()
{
    return [](int) { return cv::Scalar(90, 110, 100); };
}

// Brightness rising from 20 to 140 over the first 60 frames (2 s), then held.
static Camera rampingCamera()
{
    return [](int f)
    {
        const double v = f < 60 ? 20.0 + 2.0 * f : 140.0;
        return cv::Scalar(v, v, v);
    };
}

// Grey held at 100 while red climbs and blue falls by the same amount for 2 s.
static Camera balancingCamera()
{
    return [](int f)
    {
        const double d = f < 60 ? 30.0 - 0.5 * f : 0.0;
        return cv::Scalar(100 - d, 100, 100 + d);
    };
}

// A picture that never holds still for the first 20 s of the clock (a lamp beating against
// the frame rate), and then does -- so a wait that ignores its limit settles late instead
// of never returning.
static Camera flickeringCamera()
{
    return [](int f)
    {
        if (f >= 606) // 20 s at 33 ms
        {
            return cv::Scalar(100, 100, 100);
        }
        const double v = 100.0 + 10.0 * std::sin(f * 0.9);
        return cv::Scalar(v, v, v);
    };
}

static Camera darkCamera()
{
    return [](int) { return cv::Scalar(-1, -1, -1); };
}

int main()
{
    // ---- steady ---------------------------------------------------------------------
    {
        Rig rig;
        rig.cameras = {steadyCamera(), steadyCamera(), steadyCamera()};
        const std::vector<Outcome> o = wait(rig, 10000);
        bool all = o.size() == 3;
        for (const Outcome &x : o)
        {
            all = all && x.settled && x.frames == kSteadyFrames && x.waited_ms == 33L * kSteadyFrames;
        }
        say(all, "steady: three steady cameras each settle on their first " + std::to_string(kSteadyFrames) +
                     " frames (" + std::to_string(33L * kSteadyFrames) + " ms); got camera 1 " +
                     std::to_string(o[0].frames) + " frames, " + std::to_string(o[0].waited_ms) + " ms");
        say(rig.reads == kSteadyFrames, "steady: the wait ends on that frame -- " + std::to_string(rig.reads) +
                                            " reads, wanted " + std::to_string(kSteadyFrames));
    }

    // ---- ramp -------------------------------------------------------------------------
    {
        Rig rig;
        rig.cameras = {rampingCamera()};
        const std::vector<Outcome> o = wait(rig, 10000);
        say(o[0].settled, "ramp: a camera whose exposure ramps for 2 s settles once it holds");
        say(o[0].waited_ms >= 2000 && o[0].waited_ms <= 2000 + 33L * (kSteadyFrames + 1),
            "ramp: it is waited for through the ramp and one window after it: " + std::to_string(o[0].waited_ms) +
                " ms, wanted 2000.." + std::to_string(2000 + 33L * (kSteadyFrames + 1)));
        say(o[0].spread <= kSteadyBand, "ramp: what it settled on moved by " + oneDecimal(o[0].spread) +
                                            ", within the band");
    }

    // ---- colour -----------------------------------------------------------------------
    {
        Rig rig;
        rig.cameras = {balancingCamera()};
        const std::vector<Outcome> o = wait(rig, 10000);
        say(o[0].settled && o[0].waited_ms >= 1800,
            "colour: a camera whose white balance moves with its brightness held is waited for: " +
                std::to_string(o[0].waited_ms) + " ms, wanted at least 1800");
    }

    // ---- mixed ------------------------------------------------------------------------
    {
        Rig rig;
        rig.cameras = {steadyCamera(), rampingCamera()};
        const std::vector<Outcome> o = wait(rig, 10000);
        say(o[0].settled && o[0].waited_ms == 33L * kSteadyFrames,
            "mixed: the steady camera is timed on its own: " + std::to_string(o[0].waited_ms) + " ms");
        say(o[1].settled && o[1].waited_ms >= 2000,
            "mixed: the ramping camera is waited for: " + std::to_string(o[1].waited_ms) + " ms");
        say(rig.clock == o[1].waited_ms, "mixed: the wait ends when the slow camera settles: clock " +
                                             std::to_string(rig.clock) + " ms");
    }

    // ---- limit ------------------------------------------------------------------------
    {
        Rig rig;
        rig.cameras = {flickeringCamera(), steadyCamera()};
        const std::vector<Outcome> o = wait(rig, 10000);
        say(!o[0].settled, "limit: a camera that never steadies within the limit is not settled");
        say(o[0].waited_ms >= 10000 && o[0].waited_ms < 10000 + 33,
            "limit: it waited the limit and no more: " + std::to_string(o[0].waited_ms) + " ms");
        say(rig.clock < 10000 + 33, "limit: the wait stopped at the limit: clock " + std::to_string(rig.clock) +
                                        " ms");
        say(o[1].settled, "limit: the steady camera beside it is still settled");
    }

    // ---- dark -------------------------------------------------------------------------
    {
        Rig rig;
        rig.cameras = {darkCamera()};
        const std::vector<Outcome> o = wait(rig, 3000);
        say(!o[0].settled && o[0].frames == 0 && o[0].waited_ms >= 3000,
            "dark: a camera with no picture gave 0 frames and hit the limit after " + std::to_string(o[0].waited_ms) +
                " ms");
        say(rig.pauses > 0 && rig.pauses == rig.reads,
            "dark: every cycle with no picture paused (" + std::to_string(rig.pauses) + " of " +
                std::to_string(rig.reads) + ")");
    }

    // ---- zero -------------------------------------------------------------------------
    {
        Rig rig;
        rig.cameras = {rampingCamera()};
        const std::vector<Outcome> o = wait(rig, 0);
        say(rig.reads == 0 && !o[0].settled, "zero: a limit of 0 reads nothing (" + std::to_string(rig.reads) +
                                                 " reads)");
    }

    // ---- parse ------------------------------------------------------------------------
    {
        const Limit unset = limitFrom(nullptr);
        const Limit empty = limitFrom("");
        say(unset.ms == 10000 && !unset.pinned && !unset.refused && empty.ms == 10000,
            "parse: unset and empty are the default, 10000 ms");
        const Limit z = limitFrom("0");
        const Limit v = limitFrom("2500");
        say(z.ms == 0 && z.pinned && v.ms == 2500 && v.pinned, "parse: \"0\" and \"2500\" are pins");
        bool refused = true;
        for (const char *t : {"abc", "-5", "10s"})
        {
            const Limit r = limitFrom(t);
            refused = refused && r.refused && !r.pinned && r.ms == kDefaultLimitMs;
        }
        say(refused, "parse: \"abc\", \"-5\" and \"10s\" are refused and leave the default");
        say(kDefaultLimitMs == 10000, "parse: the default is 10000 ms");
    }

    // ---- skip -------------------------------------------------------------------------
    {
        const Limit dflt;
        const Limit z = limitFrom("0");
        const std::string reuse = whyNoWait(true, false, dflt);
        const std::string file = whyNoWait(false, true, dflt);
        const std::string zero = whyNoWait(false, false, z);
        const std::string live = whyNoWait(false, false, dflt);
        say(contains(reuse, "--reuse-calibration"), "skip: --reuse-calibration does not wait: " + reuse);
        say(contains(file, "video file"), "skip: a video file does not wait: " + file);
        say(contains(zero, "OD_SETTLE_MS=0"), "skip: OD_SETTLE_MS=0 does not wait: " + zero);
        say(live.empty(), "skip: a live board with the default waits");
    }

    // ---- line -------------------------------------------------------------------------
    {
        Outcome settled;
        settled.settled = true;
        settled.waited_ms = 1834;
        settled.frames = 56;
        Outcome late;
        late.waited_ms = 10012;
        late.frames = 300;
        late.spread = 7.4;
        Outcome dark;
        dark.waited_ms = 10000;
        const std::string a = sentence(1, settled, 10000);
        const std::string b = sentence(2, late, 10000);
        const std::string c = sentence(3, dark, 10000);
        std::cout << "     " << a << "\n     " << b << "\n     " << c << std::endl;
        say(contains(a, "SETTLE: camera 1 settled after 1834 ms"), "line: a settled camera says how long");
        say(contains(b, "SETTLE: camera 2 hit the 10000 ms limit (OD_SETTLE_MS) after 10012 ms") &&
                contains(b, "moved by 7.4"),
            "line: a camera at the limit says so, how long, and by how much it still moved");
        say(contains(c, "gave no picture") && contains(c, "OD_SETTLE_MS"), "line: a dark camera says so");
    }

    std::cout << "FAILURES: " << failures << std::endl;
    return failures == 0 ? 0 : 1;
}
