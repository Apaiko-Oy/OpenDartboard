#pragma once

#include <opencv2/opencv.hpp>
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>

#include "grey_fit.hpp"

/**
 * turnaus#2094: EVERY COLOUR CALIBRATION CHECKED WITH THE BLACK-AND-WHITE FIT.
 *
 * #2095 asks whether the fit should become the board's first method. The evidence it asks
 * for is how far the two methods place the board apart on real nights, camera by camera. So
 * after a start has sealed its geometry, each camera the colour method calibrated is fitted
 * again on the picture colour calibrated it from -- the averaged frame, or the look a camera
 * sealed (#1456) -- and one line says how far apart the two put the bull and the doubles
 * ring, and what the fit matched.
 *
 * It is a measurement and nothing else: the calibration the board scores with is the colour
 * method's, before and after, and the fit's numbers are written to the log and nowhere else.
 * It runs on a thread of its own at the lowest priority (geometry_detector.cpp), one camera
 * at a time, after `initialize` has returned, so a start takes as long as it did and scoring
 * never waits for it. A board that stops first stops it between two of its Nelder-Mead runs.
 *
 *   OD_GREY_CHECK   unset or `on`: the check runs. `off`: it does not, and the log is the
 *                   detector's before turnaus#2094
 *
 * The pure half -- the distances and the sentence -- is here, so a tester can hold it with
 * OpenCV alone.
 */
namespace grey_check
{
    /** `OD_GREY_CHECK=off` turns the check off; anything else leaves it on. */
    inline bool onFrom(const char *value)
    {
        return !(value != nullptr && std::string(value) == "off");
    }

    inline bool asked()
    {
        static const bool on = onFrom(std::getenv("OD_GREY_CHECK"));
        return on;
    }

    /** How far apart the colour method and the fit place one camera's board, in pixels. */
    struct Comparison
    {
        cv::Point2d colourBull;
        cv::Point2d fitBull;
        double bullApartPx = 0.0;
        double ringMeanPx = 0.0; // the fit's doubles ring from the colour method's, on average
        double ringMaxPx = 0.0;  // and at the point where they are furthest apart
        cv::Size2f colourRing;   // the two doubles rings' axes, for the reader
        cv::Size2f fitRing;
    };

    /** The point of `ring` nearest to `p`, as a distance, off a dense trace of the ellipse. */
    inline double distanceToRing(const std::vector<cv::Point2d> &ring, const cv::Point2d &p)
    {
        double best = 1e18;
        for (const cv::Point2d &q : ring)
        {
            best = std::min(best, std::hypot(p.x - q.x, p.y - q.y));
        }
        return best;
    }

    /** The outline of a stored ellipse, `points` evenly in its own angle. */
    inline std::vector<cv::Point2d> traceOf(const cv::RotatedRect &ellipse, int points)
    {
        std::vector<cv::Point2d> out;
        const double a = ellipse.size.width / 2.0, b = ellipse.size.height / 2.0;
        const double t = ellipse.angle * CV_PI / 180.0;
        for (int k = 0; k < points; k++)
        {
            const double s = 2.0 * CV_PI * k / points;
            const double x = a * std::cos(s), y = b * std::sin(s);
            out.push_back(cv::Point2d(ellipse.center.x + x * std::cos(t) - y * std::sin(t),
                                      ellipse.center.y + x * std::sin(t) + y * std::cos(t)));
        }
        return out;
    }

    /**
     * The colour method's bull and doubles ring (the outside of the doubles, as the
     * calibration stores it) against the fit's. The fit's ring is its own map's image of the
     * board's doubles circle at 72 points around the board; each is measured to the nearest
     * point of the colour ring, traced at 1440.
     */
    inline Comparison compare(const cv::Point2d &colourBull, const cv::RotatedRect &colourDoubles,
                              const grey_fit::Fit &fit)
    {
        Comparison c;
        c.colourBull = colourBull;
        c.fitBull = cv::Point2d(fit.h[0], fit.h[1]);
        c.bullApartPx = std::hypot(c.fitBull.x - colourBull.x, c.fitBull.y - colourBull.y);
        c.colourRing = colourDoubles.size;
        c.fitRing = grey_fit::ringOf(fit, grey_fit::kUnitMm).size;

        const std::vector<cv::Point2d> colour = traceOf(colourDoubles, 1440);
        double sum = 0.0;
        const int points = 72;
        for (int k = 0; k < points; k++)
        {
            const double t = k * 2.0 * CV_PI / points;
            const double d = distanceToRing(colour, grey_fit::imageOf(fit.h, std::cos(t), std::sin(t)));
            sum += d;
            c.ringMaxPx = std::max(c.ringMaxPx, d);
        }
        c.ringMeanPx = sum / points;
        return c;
    }

    inline std::string fixedOf(double v, int places)
    {
        char buffer[48];
        std::snprintf(buffer, sizeof buffer, "%.*f", places, v);
        return buffer;
    }

    /** The one line a checked camera gets. `camera` counts from 1. */
    inline std::string sentence(int camera, const Comparison &c, const grey_fit::Fit &fit)
    {
        auto point = [](const cv::Point2d &p) { return "(" + fixedOf(p.x, 1) + "," + fixedOf(p.y, 1) + ")"; };
        auto axes = [](const cv::Size2f &s)
        { return std::to_string((int)std::lround(s.width)) + "x" + std::to_string((int)std::lround(s.height)); };
        return "GREY CHECK: camera " + std::to_string(camera) + ", calibrated by colour, checked with the "
               "black-and-white fit on the same picture: bull " + fixedOf(c.bullApartPx, 1) + " px apart (colour " +
               point(c.colourBull) + ", fit " + point(c.fitBull) + "), doubles ring " + fixedOf(c.ringMeanPx, 1) +
               " px apart on average and " + fixedOf(c.ringMaxPx, 1) + " px at most (colour " + axes(c.colourRing) +
               ", fit " + axes(c.fitRing) + " px), match " + fixedOf(fit.match, 3) + " against a limit of " +
               fixedOf(grey_fit::minimumMatch(), 3) + ", in " + fixedOf(fit.seconds, 1) +
               " s; the board scores with the colour calibration (turnaus#2094) [OD_GREY_CHECK=off]";
    }
}
