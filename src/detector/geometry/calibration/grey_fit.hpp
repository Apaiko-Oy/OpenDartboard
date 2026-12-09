#pragma once

#include <opencv2/opencv.hpp>
#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdlib>
#include <string>
#include <utility>
#include <vector>

/**
 * turnaus#2093: THE BOARD FOUND IN BLACK AND WHITE, FOR A CAMERA THE COLOUR METHOD REFUSES.
 *
 * Every stage of the colour calibration starts from a red/green key, so a room whose light
 * moves the board's red and green moves the calibration: the trial of 2026-12-09
 * (~/opendartboard/grey-trial-20261209/) placed the board on 30 of 81 pictures made from the
 * club's start-up stills under nine simulated lights, and on none of the nine in warm light.
 * The black and white beds do not move with the light. This finds the board from them alone.
 *
 *   1. THE BULL, where the bed edges meet. A bed edge is a straight line through the bull
 *      whatever the perspective, so a point the strong edges of the picture point at from
 *      every direction is a bull. The three best such points, 40 px apart, are kept.
 *   2. THE BOARD, a template of the beds -- white, black, and the doubles and trebles at a
 *      grey between -- carried into the picture by a plane map (eight numbers: the bull, a
 *      2x2 linear part and a perspective pair) and fitted by Nelder-Mead to the grey picture,
 *      from 108 starts per bull point on a wide blur, the best eight refined on narrower
 *      blurs. The score is a normalised correlation, taken in five sectors of 72 degrees
 *      and averaged, so light that falls off across the board does not count against it.
 *
 * The score is the gate: 1 is a perfect match. In the trial the 81 lit pictures read
 * 0.940..0.968, washed out, blurred, an arm in front and a board cut off by the frame
 * 0.84..0.96, a board half hidden 0.60 (and its rings were wrong), no board or a scrambled
 * picture 0.24..0.33. `OD_GREY_FIT_MIN` moves the limit; 0.80 is the default.
 *
 * WHAT IT DOES NOT KNOW: which bed is the 20. The template is the same every 36 degrees, so
 * the map is right up to a turn of the board by a multiple of two beds. The wires it places
 * are the board's wires whichever turn it is; which of them bounds the 20 is
 * orientation_processing's question, asked of the fitted geometry exactly as it is asked of
 * the colour path's (grey_rescue.hpp).
 *
 * Pure over a picture: OpenCV only, so a tester can hold it with nothing else.
 */
namespace grey_fit
{
    /** What `OD_GREY_FIT` asks. */
    enum class Mode
    {
        Backup, // unset or `on`: a camera the colour method refuses is tried with the fit
        Off,    // `off`: no backup, the detector before turnaus#2093
        Always, // `always`: the fit is the method for every camera and colour is not read.
                // A measuring switch, for the scoring check; not for a board.
    };

    inline Mode modeFrom(const char *value)
    {
        const std::string v = value ? std::string(value) : std::string();
        if (v == "off")
        {
            return Mode::Off;
        }
        if (v == "always")
        {
            return Mode::Always;
        }
        return Mode::Backup;
    }

    inline Mode asked()
    {
        static const Mode mode = modeFrom(std::getenv("OD_GREY_FIT"));
        return mode;
    }

    inline const char *wordOf(Mode mode)
    {
        return mode == Mode::Off ? "off" : mode == Mode::Always ? "always" : "on";
    }

    inline constexpr double kDefaultMinimumMatch = 0.80;

    /** `OD_GREY_FIT_MIN`, a match in (0, 1); anything else is ignored and the default stands. */
    inline double minimumMatchFrom(const char *value)
    {
        const double v = value ? std::atof(value) : -1.0;
        return (v > 0.0 && v < 1.0) ? v : kDefaultMinimumMatch;
    }

    inline double minimumMatch()
    {
        static const double limit = minimumMatchFrom(std::getenv("OD_GREY_FIT_MIN"));
        return limit;
    }

    /** The radius the template's unit is, millimetres: the outside of the doubles ring. */
    inline constexpr double kUnitMm = 170.0;

    struct Fit
    {
        bool ran = false;     // a picture was there to fit
        double match = -1.0;  // the normalised correlation, 1 = perfect
        double h[8] = {0, 0, 0, 0, 0, 0, 0, 0}; // cx cy a b c d p q
        double seconds = 0.0;
        int bullPoints = 0;   // how many meeting points the fit started from
        bool stopped = false; // turnaus#2094: `stop` was raised before the fit finished; match is -1
    };

    /** image = c + A u / (1 + p.u), u in units of the doubles ring's outside. */
    inline cv::Point2d imageOf(const double *h, double u, double v)
    {
        const double w = 1 + h[6] * u + h[7] * v;
        return cv::Point2d(h[0] + (h[2] * u + h[3] * v) / w, h[1] + (h[4] * u + h[5] * v) / w);
    }

    /** The same map as a homography, board units -> image. */
    inline cv::Matx33d homographyOf(const double *h)
    {
        return cv::Matx33d(h[2] + h[0] * h[6], h[3] + h[0] * h[7], h[0],
                           h[4] + h[1] * h[6], h[5] + h[1] * h[7], h[1],
                           h[6], h[7], 1.0);
    }

    /**
     * The image of the board circle of `radiusMm`, as the ellipse the rest of the detector
     * stores. A plane map carries a circle to a conic, so fitEllipse over its points is that
     * conic and not an approximation of it.
     */
    inline cv::RotatedRect ringOf(const Fit &fit, double radiusMm)
    {
        std::vector<cv::Point2f> points;
        for (int k = 0; k < 72; k++)
        {
            const double t = k * 5.0 * CV_PI / 180.0;
            const cv::Point2d p = imageOf(fit.h, radiusMm / kUnitMm * std::cos(t), radiusMm / kUnitMm * std::sin(t));
            points.push_back(cv::Point2f((float)p.x, (float)p.y));
        }
        return cv::fitEllipse(points);
    }

    namespace detail
    {
        typedef std::vector<double> P;

        struct Sample
        {
            double u, v, t;
            int cell;
        };

        /**
         * The board as the trial drew it: white beds 1, black beds and the surround 0, the
         * doubles and trebles 0.45 (red and green are mid-grey in any light). A wire is
         * at every 18 degrees from the template's up, and 1.2 degrees either side of one is
         * not sampled. Radii in millimetres over kUnitMm.
         */
        inline const std::vector<Sample> &boardSamples()
        {
            static const std::vector<Sample> samples = []
            {
                std::vector<Sample> out;
                for (double r = 22; r <= 184; r += 4)
                {
                    for (int k = 0; k < 160; k++)
                    {
                        const double deg = k * 360.0 / 160;
                        const double in = std::fmod(deg, 18.0);
                        if (in < 1.2 || in > 16.8)
                        {
                            continue;
                        }
                        const bool white = ((int)(deg / 18)) % 2 == 0;
                        const double t = r > 171 ? 0.0
                                         : ((r > 98.5 && r < 107.5) || (r > 161.5)) ? 0.45
                                         : white ? 1.0
                                                 : 0.0;
                        Sample s;
                        s.u = r / kUnitMm * std::sin(deg * CV_PI / 180);
                        s.v = -r / kUnitMm * std::cos(deg * CV_PI / 180);
                        s.t = t;
                        s.cell = (int)(deg / 72);
                        out.push_back(s);
                    }
                }
                return out;
            }();
            return samples;
        }

        inline double matchOf(const cv::Mat &g, const P &h)
        {
            double n[5] = {0}, st[5] = {0}, sx[5] = {0}, stt[5] = {0}, sxx[5] = {0}, stx[5] = {0};
            for (const Sample &s : boardSamples())
            {
                const double w = 1 + h[6] * s.u + h[7] * s.v;
                if (w < 0.2)
                {
                    return -1;
                }
                const double x = h[0] + (h[2] * s.u + h[3] * s.v) / w, y = h[1] + (h[4] * s.u + h[5] * s.v) / w;
                const int ix = (int)std::floor(x), iy = (int)std::floor(y);
                double v = 0;
                if (ix >= 0 && iy >= 0 && ix < g.cols - 1 && iy < g.rows - 1)
                {
                    const float *a = g.ptr<float>(iy) + ix, *b = g.ptr<float>(iy + 1) + ix;
                    const double fx = x - ix, fy = y - iy;
                    v = (a[0] * (1 - fx) + a[1] * fx) * (1 - fy) + (b[0] * (1 - fx) + b[1] * fx) * fy;
                }
                const int c = s.cell;
                n[c]++;
                st[c] += s.t;
                sx[c] += v;
                stt[c] += s.t * s.t;
                sxx[c] += v * v;
                stx[c] += s.t * v;
            }
            double sum = 0;
            for (int c = 0; c < 5; c++)
            {
                const double vt = stt[c] - st[c] * st[c] / n[c], vx = sxx[c] - sx[c] * sx[c] / n[c];
                sum += vx < 1e-3 ? 0 : (stx[c] - st[c] * sx[c] / n[c]) / std::sqrt(vt * vx);
            }
            return sum / 5;
        }

        /**
         * Nelder-Mead over the eight numbers, maximising the match; `best` is moved to the best
         * vertex. turnaus#2094: a raised `stop` ends it at the next iteration; the caller then
         * throws the answer away.
         */
        inline double simplex(const cv::Mat &g, P &best, double step, int iterations,
                              const std::atomic<bool> *stop = nullptr)
        {
            const int N = 8;
            const double size = 0.5 * (std::hypot(best[2], best[4]) + std::hypot(best[3], best[5]));
            std::vector<std::pair<double, P>> s;
            s.push_back({-matchOf(g, best), best});
            for (int i = 0; i < N; i++)
            {
                P p = best;
                p[i] += i < 2 ? step * size * 0.3 : i < 6 ? step * size : step;
                s.push_back({-matchOf(g, p), p});
            }
            auto less = [](const std::pair<double, P> &a, const std::pair<double, P> &b) { return a.first < b.first; };
            for (int it = 0; it < iterations; it++)
            {
                if (stop != nullptr && stop->load(std::memory_order_relaxed))
                {
                    break;
                }
                std::sort(s.begin(), s.end(), less);
                if (s[N].first - s[0].first < 1e-7)
                {
                    break;
                }
                P c(N, 0.0);
                for (int i = 0; i < N; i++)
                {
                    for (int j = 0; j < N; j++)
                    {
                        c[j] += s[i].second[j] / N;
                    }
                }
                auto mix = [&](double t)
                {
                    P p(N);
                    for (int j = 0; j < N; j++)
                    {
                        p[j] = c[j] + t * (s[N].second[j] - c[j]);
                    }
                    return p;
                };
                const P r = mix(-1);
                const double fr = -matchOf(g, r);
                if (fr < s[0].first)
                {
                    const P e = mix(-2);
                    const double fe = -matchOf(g, e);
                    s[N] = fe < fr ? std::make_pair(fe, e) : std::make_pair(fr, r);
                }
                else if (fr < s[N - 1].first)
                {
                    s[N] = {fr, r};
                }
                else
                {
                    const P k = mix(fr < s[N].first ? -0.5 : 0.5);
                    const double fk = -matchOf(g, k);
                    if (fk < std::min(fr, s[N].first))
                    {
                        s[N] = {fk, k};
                    }
                    else
                    {
                        for (int i = 1; i <= N; i++)
                        {
                            for (int j = 0; j < N; j++)
                            {
                                s[i].second[j] = 0.5 * (s[i].second[j] + s[0].second[j]);
                            }
                            s[i].first = -matchOf(g, s[i].second);
                        }
                    }
                }
            }
            std::sort(s.begin(), s.end(), less);
            best = s[0].second;
            return -s[0].first;
        }

        /**
         * Points the picture's strong edges point at from many directions: an edge pixel
         * votes for a candidate centre when the line through it along the edge passes
         * within 4 px of that centre, binned by the direction it lies in, each of 40 bins
         * capped so one long edge cannot outvote a star. 30..300 px from the centre.
         */
        inline std::vector<cv::Point2d> meetingPoints(const cv::Mat &grey, int want,
                                                      const std::atomic<bool> *stop = nullptr)
        {
            cv::Mat soft, dx, dy;
            cv::GaussianBlur(grey, soft, cv::Size(0, 0), 1.5);
            cv::Sobel(soft, dx, CV_32F, 1, 0);
            cv::Sobel(soft, dy, CV_32F, 0, 1);
            cv::Mat mag;
            cv::magnitude(dx, dy, mag);
            cv::Scalar mean, dev;
            cv::meanStdDev(mag, mean, dev);
            const float floorMag = (float)(mean[0] + 0.7 * dev[0]);
            struct E
            {
                float x, y, nx, ny;
            };
            std::vector<E> edges;
            for (int y = 4; y < mag.rows - 4; y += 2)
            {
                for (int x = 4; x < mag.cols - 4; x += 2)
                {
                    const float m = mag.at<float>(y, x);
                    if (m > floorMag)
                    {
                        edges.push_back({(float)x, (float)y, dx.at<float>(y, x) / m, dy.at<float>(y, x) / m});
                    }
                }
            }
            // The trial searched x in 160..cols-160 and y in 40..rows-40 of a 1280x720 frame.
            const int marginX = grey.cols / 8, marginY = grey.rows / 18;
            std::vector<std::pair<double, cv::Point2d>> all;
            for (int cy = marginY; cy < grey.rows - marginY; cy += 8)
            {
                if (stop != nullptr && stop->load(std::memory_order_relaxed))
                {
                    return {}; // turnaus#2094: the caller sees the stop and says so
                }
                for (int cx = marginX; cx < grey.cols - marginX; cx += 8)
                {
                    float bins[40] = {0};
                    for (const E &e : edges)
                    {
                        const float rx = e.x - cx, ry = e.y - cy, d2 = rx * rx + ry * ry;
                        if (d2 < 900 || d2 > 90000)
                        {
                            continue;
                        }
                        if (std::fabs(rx * e.nx + ry * e.ny) < 4)
                        {
                            bins[(int)((std::atan2(ry, rx) + CV_PI) / (2 * CV_PI) * 39.99)]++;
                        }
                    }
                    double v = 0;
                    for (float b : bins)
                    {
                        v += std::min(b, 40.f);
                    }
                    all.push_back({v, cv::Point2d(cx, cy)});
                }
            }
            std::stable_sort(all.begin(), all.end(),
                             [](const std::pair<double, cv::Point2d> &a, const std::pair<double, cv::Point2d> &b)
                             { return a.first > b.first; });
            std::vector<cv::Point2d> out;
            for (const auto &p : all)
            {
                bool apart = true;
                for (const auto &q : out)
                {
                    if (cv::norm(p.second - q) < 40)
                    {
                        apart = false;
                    }
                }
                if (apart)
                {
                    out.push_back(p.second);
                }
                if ((int)out.size() == want)
                {
                    break;
                }
            }
            return out;
        }
    }

    /**
     * Find the board in `frame` (BGR or grey). `ran` is false only for an empty picture.
     *
     * turnaus#2094: `stop`, where given, is read between the Nelder-Mead runs, so a board
     * that stops while its background check is fitting is not held for the rest of the fit.
     * A raised stop gives `stopped` and no match. Given nothing, the fit is #2093's exactly.
     */
    inline Fit fitBoard(const cv::Mat &frame, const std::atomic<bool> *stop = nullptr)
    {
        auto stopping = [stop] { return stop != nullptr && stop->load(); };
        using namespace detail;
        Fit out;
        if (frame.empty())
        {
            return out;
        }
        out.ran = true;
        const double t0 = (double)cv::getTickCount();
        cv::Mat g;
        if (frame.channels() == 3)
        {
            cv::cvtColor(frame, g, cv::COLOR_BGR2GRAY);
        }
        else
        {
            g = frame.clone();
        }
        g.convertTo(g, CV_32F);
        cv::Mat wide, mid, fine;
        cv::GaussianBlur(g, wide, cv::Size(0, 0), 7);
        cv::GaussianBlur(g, mid, cv::Size(0, 0), 3);
        cv::GaussianBlur(g, fine, cv::Size(0, 0), 1);

        std::vector<std::pair<double, P>> found;
        const std::vector<cv::Point2d> bulls = meetingPoints(g, 3, stop);
        if (stopping())
        {
            out.stopped = true;
            return out;
        }
        out.bullPoints = (int)bulls.size();
        for (const cv::Point2d &c : bulls)
        {
            for (double a : {200., 270., 340.})
            {
                for (double f : {0.45, 0.6, 0.8})
                {
                    for (double q : {0.0, -0.25})
                    {
                        for (int k = 0; k < 6; k++)
                        {
                            const double t = k * 6 * CV_PI / 180;
                            if (stopping())
                            {
                                out.stopped = true;
                                return out;
                            }
                            P h = {c.x, c.y, a * std::cos(t), -a * std::sin(t), a * f * std::sin(t), a * f * std::cos(t),
                                   q * std::sin(t), q * std::cos(t)};
                            const double s = simplex(wide, h, 0.12, 120, stop);
                            found.push_back({s, h});
                        }
                    }
                }
            }
        }
        std::stable_sort(found.begin(), found.end(),
                         [](const std::pair<double, P> &a, const std::pair<double, P> &b) { return a.first > b.first; });
        double best = -1;
        P h(8, 0.0);
        for (size_t i = 0; i < found.size() && i < 8; i++)
        {
            if (stopping())
            {
                out.stopped = true;
                return out;
            }
            P p = found[i].second;
            simplex(wide, p, 0.06, 400, stop);
            simplex(mid, p, 0.03, 500, stop);
            simplex(fine, p, 0.01, 500, stop);
            const double s = simplex(fine, p, 0.01, 500, stop);
            if (stopping())
            {
                out.stopped = true;
                return out;
            }
            if (s > best)
            {
                best = s;
                h = p;
            }
        }
        out.match = best;
        for (int i = 0; i < 8; i++)
        {
            out.h[i] = h[i];
        }
        out.seconds = ((double)cv::getTickCount() - t0) / cv::getTickFrequency();
        return out;
    }
}
