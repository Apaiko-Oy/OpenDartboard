#pragma once
// turnaus#2092: a board waits for its cameras to settle before it takes the picture it
// calibrates from. Pure over pictures and a clock, so testers/i2092_settle_check.cpp holds
// the decision on synthetic frames without a camera; scorer.cpp is the only caller.
//
// WHY. Calibration averages thirty frames (`readAveraged(30)`), and until this it took them
// the instant the last camera opened. On the club board's log of 2026-11-17
// (harrows-20261117/board.log) the first of those frames arrives about 0.4 s after the
// cameras open and the thirtieth about 2.2 s after, and on two of its three starts all three
// cameras were refused on that averaged picture -- camera 3 because 72.1% (75.5% on the
// other start) of its WHOLE picture keyed as dartboard red or green, which is a colour cast
// over everything rather than a board -- and every one of them calibrated on #1445's first
// further look, a single frame taken about 2.5 s later. A UVC camera that has just opened is
// still running its automatic exposure and white balance, and that is the likeliest reading.
// It has NOT been measured: nobody recorded the frames of those starts. What this file can
// say is that the averaged picture was taken over the first two seconds of three cameras'
// lives and that a later single frame was not refused.
//
// WHAT "SETTLED" MEANS HERE. One number per colour per frame: the mean of the picture's
// blue, green and red. A camera has settled when, over its last kSteadyFrames frames, each
// of those three means stayed within a band of kSteadyBand levels (of 255). Brightness is
// all three moving together and white balance is one moving against the others, so the one
// test covers both. Means over 921,600 pixels barely move with sensor noise; a camera
// ramping its exposure moves them by tens of levels in a second. The band and the window
// are chosen, not measured on the rig -- no start's frames were kept -- and the wait is
// bounded either way, so a camera that never reads as steady (a flickering lamp beating
// against the frame rate, say) costs the limit and is then calibrated on as it is.
//
// SATURATED IS NOT SETTLED (turnaus#2099). A picture whose mean blue, green and red are ALL at
// or above kSaturatedHigh -- or all at or below kSaturatedLow -- is a camera that has not yet
// set its exposure: white (or black) all over, and as steady as a picture can be, because
// there is nothing in it to move. Such a camera is not settled however still it holds; it is
// waited for until its picture is steady AND not saturated, or until the limit. "Every
// colour" is deliberate: a picture whose red alone sits near the top is a colour cast (#2092's
// own subject), and the band already says whether it is still moving. The first time a
// camera's window is steady but saturated, the wait says so once (`onSaturated`). 250 and 5
// are chosen, not measured: no start kept its frames.
//
// THE LIMIT. OD_SETTLE_MS, default 10000. `0` is the pre-#2092 board: no wait at all,
// which is this file's falsifier and a pin for anybody who wants the old start back. A
// value that is not a whole number of milliseconds is no pin, said once at WARN.
//
// WHEN THERE IS NO WAIT AT ALL (scorer.cpp decides; said there in its own line):
//   - `--reuse-calibration` with a cache on disk: this start scores on what the last start
//     measured and does not calibrate on its own pictures (#1330).
//   - any source that is a video FILE: a recording has no exposure to settle, and reading
//     it ahead would move the calibration window every replay is measured on (#1551).

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <functional>
#include <string>
#include <vector>

#include <opencv2/core.hpp>

namespace camera_settle
{
    constexpr long kDefaultLimitMs = 10000;
    constexpr int kSteadyFrames = 15;   // half a second at the rig's 30 fps
    constexpr double kSteadyBand = 3.0; // levels of 255, per colour mean
    constexpr double kSaturatedHigh = 250.0; // turnaus#2099: every colour's mean at or above
    constexpr double kSaturatedLow = 5.0;    // ... or every colour's mean at or below

    /** The mean blue, green and red of one picture. A grey picture is the same three times. */
    struct Means
    {
        double b = 0.0;
        double g = 0.0;
        double r = 0.0;
    };

    /** turnaus#2099: white or black all over -- every colour's mean at the top, or at the bottom. */
    inline bool saturated(const Means &m)
    {
        return (m.b >= kSaturatedHigh && m.g >= kSaturatedHigh && m.r >= kSaturatedHigh) ||
               (m.b <= kSaturatedLow && m.g <= kSaturatedLow && m.r <= kSaturatedLow);
    }

    inline Means meansOf(const cv::Mat &image)
    {
        const cv::Scalar m = cv::mean(image);
        Means out;
        out.b = m[0];
        if (image.channels() >= 3)
        {
            out.g = m[1];
            out.r = m[2];
        }
        else
        {
            out.g = m[0];
            out.r = m[0];
        }
        return out;
    }

    /** OD_SETTLE_MS, read. `refused` is a value that is not a whole number of ms. */
    struct Limit
    {
        long ms = kDefaultLimitMs;
        bool pinned = false;
        bool refused = false;
        std::string text;
    };

    inline Limit limitFrom(const char *text)
    {
        Limit out;
        if (text == nullptr || *text == '\0')
        {
            return out;
        }
        out.text = text;
        char *end = nullptr;
        const long v = std::strtol(text, &end, 10);
        if (end == text || *end != '\0' || v < 0)
        {
            out.refused = true;
            return out;
        }
        out.ms = v;
        out.pinned = true;
        return out;
    }

    inline const Limit &limit()
    {
        static const Limit l = limitFrom(std::getenv("OD_SETTLE_MS"));
        return l;
    }

    /**
     * Why this start does not wait at all, in the words the log says, or empty when it
     * waits. `reusing` is --reuse-calibration with a cache file on disk; `any_file` is any
     * source being a video file.
     */
    inline std::string whyNoWait(bool reusing, bool any_file, const Limit &l)
    {
        if (reusing)
        {
            return "SETTLE: not waiting for the cameras to settle: --reuse-calibration scores on the "
                   "calibration the last start measured, so this start does not calibrate on its own "
                   "pictures (turnaus#2092)";
        }
        if (any_file)
        {
            return "SETTLE: not waiting for the cameras to settle: a video file has no exposure to "
                   "settle, and reading it ahead would move the calibration window the replays are "
                   "measured on (turnaus#2092, #1551)";
        }
        if (l.ms == 0)
        {
            return "SETTLE: OD_SETTLE_MS=0 is set: calibration averages the first frames the cameras "
                   "give, as before turnaus#2092";
        }
        return "";
    }

    /** One camera, watched frame by frame until it has settled. Settled stays settled. */
    class Watch
    {
    public:
        void see(const Means &m, long at_ms)
        {
            frames_++;
            last_.push_back(m);
            if ((int)last_.size() > kSteadyFrames)
            {
                last_.erase(last_.begin());
            }
            if (settled_at_ms_ < 0 && (int)last_.size() == kSteadyFrames && spread() <= kSteadyBand)
            {
                if (saturated(last_.back()))
                {
                    held_saturated_ = true;
                }
                else
                {
                    settled_at_ms_ = at_ms;
                }
            }
        }

        /** The latest picture's means; zero with none. */
        Means latest() const { return last_.empty() ? Means{} : last_.back(); }
        /** Whether the latest picture is saturated (turnaus#2099). */
        bool saturatedNow() const { return !last_.empty() && saturated(last_.back()); }
        /** Whether it has ever held steady while saturated, which is a wait #2092 would have ended. */
        bool heldSaturated() const { return held_saturated_; }

        bool settled() const { return settled_at_ms_ >= 0; }
        long settledAtMs() const { return settled_at_ms_; }
        int frames() const { return frames_; }

        /** The widest band any one colour's mean moved in over the frames held, 0 with none. */
        double spread() const
        {
            if (last_.empty())
            {
                return 0.0;
            }
            double lo[3] = {last_[0].b, last_[0].g, last_[0].r};
            double hi[3] = {lo[0], lo[1], lo[2]};
            for (const Means &m : last_)
            {
                const double v[3] = {m.b, m.g, m.r};
                for (int c = 0; c < 3; c++)
                {
                    lo[c] = std::min(lo[c], v[c]);
                    hi[c] = std::max(hi[c], v[c]);
                }
            }
            return std::max({hi[0] - lo[0], hi[1] - lo[1], hi[2] - lo[2]});
        }

    private:
        std::vector<Means> last_;
        int frames_ = 0;
        long settled_at_ms_ = -1;
        bool held_saturated_ = false;
    };

    /** What one camera's wait came to. */
    struct Outcome
    {
        bool settled = false;
        long waited_ms = 0; // from the start of the wait to the frame it settled on, or to the limit
        int frames = 0;     // pictures it gave while it was waited for
        double spread = 0.0;
        Means means;            // the last picture it gave (turnaus#2099)
        bool saturated = false; // that picture was saturated (turnaus#2099)
    };

    /**
     * The wait. `read` answers one picture per camera (an empty Mat is no picture this
     * cycle), `now_ms` is a monotonic clock, `pause` is called after a cycle in which NO
     * camera gave a picture, so a board whose cameras have gone quiet sleeps rather than
     * spins. Ends when every camera has settled or when `limit_ms` has passed since the first
     * read, whichever is first. A camera that settles is not watched any further.
     * `on_saturated` (may be empty) is told once per camera, the first time its picture held
     * steady but saturated (turnaus#2099): camera index, that picture's means, ms into the wait.
     */
    inline std::vector<Outcome> waitForCameras(
        size_t cameras, const std::function<std::vector<cv::Mat>()> &read, const std::function<long()> &now_ms,
        long limit_ms, const std::function<void()> &pause,
        const std::function<void(size_t, const Means &, long)> &on_saturated = nullptr)
    {
        std::vector<Watch> watches(cameras);
        const long began = now_ms();
        long now = began;
        for (;;)
        {
            bool everyone = true;
            for (const Watch &w : watches)
            {
                everyone = everyone && w.settled();
            }
            if (everyone || now - began >= limit_ms)
            {
                break;
            }
            const std::vector<cv::Mat> pictures = read();
            now = now_ms();
            bool any = false;
            for (size_t i = 0; i < cameras && i < pictures.size(); i++)
            {
                if (pictures[i].empty() || watches[i].settled())
                {
                    continue;
                }
                any = true;
                const bool told = watches[i].heldSaturated();
                watches[i].see(meansOf(pictures[i]), now - began);
                if (!told && watches[i].heldSaturated() && on_saturated)
                {
                    on_saturated(i, watches[i].latest(), now - began);
                }
            }
            if (!any && pause)
            {
                pause();
                now = now_ms();
            }
        }
        std::vector<Outcome> out(cameras);
        for (size_t i = 0; i < cameras; i++)
        {
            out[i].settled = watches[i].settled();
            out[i].waited_ms = out[i].settled ? watches[i].settledAtMs() : now - began;
            out[i].frames = watches[i].frames();
            out[i].spread = watches[i].spread();
            out[i].means = watches[i].latest();
            out[i].saturated = watches[i].saturatedNow();
        }
        return out;
    }

    inline std::string oneDecimal(double v)
    {
        char buf[32];
        std::snprintf(buf, sizeof(buf), "%.1f", v);
        return buf;
    }

    inline std::string meansText(const Means &m)
    {
        return oneDecimal(m.b) + ", " + oneDecimal(m.g) + " and " + oneDecimal(m.r);
    }

    inline std::string whichEnd(const Means &m)
    {
        return m.b >= kSaturatedHigh ? "at or above " + oneDecimal(kSaturatedHigh)
                                     : "at or below " + oneDecimal(kSaturatedLow);
    }

    /** turnaus#2099: said once, when a camera first holds steady on a saturated picture. */
    inline std::string saturatedSentence(int camera, const Means &m, long at_ms)
    {
        return "SETTLE: camera " + std::to_string(camera) + " is steady but saturated after " +
               std::to_string(at_ms) + " ms -- the mean blue, green and red of its picture are " + meansText(m) +
               ", every one " + whichEnd(m) + ", which is a camera that has not set its exposure yet; "
               "waiting for the saturated picture to clear (turnaus#2099)";
    }

    /** The per-camera line: how long it was waited for, and whether it settled or hit the limit. */
    inline std::string sentence(int camera, const Outcome &o, long limit_ms)
    {
        const std::string who = "SETTLE: camera " + std::to_string(camera);
        if (o.settled)
        {
            return who + " settled after " + std::to_string(o.waited_ms) + " ms and " + std::to_string(o.frames) +
                   " frames -- the mean blue, green and red of its picture (" + meansText(o.means) +
                   " of 255) each stayed within a band of " + oneDecimal(kSteadyBand) + " levels over its last " +
                   std::to_string(kSteadyFrames) + " frames and are not saturated, so calibration does not average a camera still adjusting its exposure and "
                   "white balance (turnaus#2092)";
        }
        if (o.frames == 0)
        {
            return who + " gave no picture in " + std::to_string(o.waited_ms) + " ms and hit the " +
                   std::to_string(limit_ms) + " ms limit (OD_SETTLE_MS); calibration reads it as it is "
                   "(turnaus#2092)";
        }
        if (o.saturated && o.spread <= kSteadyBand)
        {
            return who + " hit the " + std::to_string(limit_ms) + " ms limit (OD_SETTLE_MS) after " +
                   std::to_string(o.waited_ms) + " ms and " + std::to_string(o.frames) +
                   " frames still saturated -- the mean blue, green and red of its picture are " +
                   meansText(o.means) + ", every one " + whichEnd(o.means) +
                   "; it is calibrated on as it is (turnaus#2099)";
        }
        return who + " hit the " + std::to_string(limit_ms) + " ms limit (OD_SETTLE_MS) after " +
               std::to_string(o.waited_ms) + " ms and " + std::to_string(o.frames) +
               " frames still changing -- over its last " +
               std::to_string(std::min(o.frames, kSteadyFrames)) + " frames one colour's mean moved by " +
               oneDecimal(o.spread) + " of 255 against the " + oneDecimal(kSteadyBand) +
               " a settled camera stays within; it is calibrated on as it is (turnaus#2092)";
    }
}
