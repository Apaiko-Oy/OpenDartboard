#pragma once

#include <opencv2/opencv.hpp>
#include <cmath>
#include <ctime>
#include <string>
#include <vector>

#include "logging.hpp"
#include "geometry_calibration.hpp"
#include "grey_fit.hpp"
#include "orientation_processing.hpp"
#include "perspective_processing.hpp"
#include "ring_identity.hpp"
#include "wire_model.hpp"
#include "wire_processing.hpp"

/**
 * turnaus#2093: A CALIBRATION MADE FROM THE BLACK-AND-WHITE FIT (grey_fit.hpp).
 *
 * What the rest of the detector reads off a camera is what the colour path writes into a
 * DartboardCalibration, and nothing else: the bull, the six ring ellipses (scoring's ring
 * tests, and the doubles conic and the bull are what wire_model::planeOf builds the board
 * plane from), the twenty wire endpoints with the wire fit's numbers beside them, and the
 * orientation -- which wire bounds the 20. This writes the same fields from a fit:
 *
 *   rings        each the image of the board's own circle (DartboardSpec's radii) through
 *                the fitted map, so the conic the plane is built from is the fitted board's
 *                doubles ring and the held-out rings are where the same map puts them
 *   bull         the fitted map's centre, to a fraction of a pixel; `bullCenter` rounds it
 *   wires        the template's wires, four points along each, given to the colour path's
 *                own twenty-fold fit (wire_model::fitTwentyFold, ringFrom) on the plane the
 *                colour path would build -- so the endpoints are in the colour path's form,
 *                at its radius, in its order, and R says how well the fitted map's wires and
 *                the plane through its doubles ring agree (1 if they are one map)
 *   orientation  orientation_processing::processOrientation, the colour path's own step,
 *                on the fitted geometry. It reads the board's printed numbers and the clip
 *                wires off the frame through the wires and rings, and never the colour
 *                mask (the argument is unused), so it is the same question asked the same way.
 *
 * `look` keeps the refused reading's frame evidence and is made to say a doubles ring was
 * traced at the fitted radius, so conicOfDoublesFor reads x1.0: the fitted conic IS the
 * doubles ring, whatever the colour said the span was.
 *
 * Nothing here decides whether the camera is used: `sees_board` is set by the caller
 * (geometry_calibration.cpp) from the match against the limit and the wires' readability.
 */
namespace grey_rescue
{
    /** The calibration a fit describes. `refused` lends its frame evidence; it may be blank. */
    inline DartboardCalibration calibrationOf(const cv::Mat &frame, int cameraIdx, const grey_fit::Fit &fit,
                                              const DartboardCalibration &refused, bool debugMode)
    {
        DartboardCalibration calibration;
        calibration.camera_index = cameraIdx;
        calibration.capture_width = frame.cols;
        calibration.capture_height = frame.rows;
        calibration.timestamp = static_cast<uint64_t>(time(nullptr));
        calibration.frameCenter = refused.frameCenter.x != 0 || refused.frameCenter.y != 0
                                      ? refused.frameCenter
                                      : cv::Point(frame.cols / 2, frame.rows / 2);
        calibration.look = refused.look;

        const perspective_processing::DartboardSpec spec;
        ellipse_processing::EllipseBoundaryData &e = calibration.ellipses;
        e.outerDoubleEllipse = grey_fit::ringOf(fit, spec.outerDoubleRadius);
        e.innerDoubleEllipse = grey_fit::ringOf(fit, spec.innerDoubleRadius);
        e.outerTripleEllipse = grey_fit::ringOf(fit, spec.outerTripleRadius);
        e.innerTripleEllipse = grey_fit::ringOf(fit, spec.innerTripleRadius);
        e.outerBullEllipse = grey_fit::ringOf(fit, spec.bull25Radius);
        e.innerBullEllipse = grey_fit::ringOf(fit, spec.bullRadius);
        e.hasValidDoubles = true;
        e.hasValidTriples = true;
        e.hasValidBulls = true;
        e.hasDetectedEllipses = true;
        e.validOuterPoints = 120; // every ray of the residual sweep: the ring is a map's, not a trace's
        e.validInnerPoints = 120;

        const cv::Point2f bull((float)fit.h[0], (float)fit.h[1]);
        calibration.bullSubpixel = bull;
        calibration.bullCenter = cv::Point((int)std::lround(fit.h[0]), (int)std::lround(fit.h[1]));
        e.offsetX = e.outerDoubleEllipse.center.x - bull.x;
        e.offsetY = e.outerDoubleEllipse.center.y - bull.y;
        e.offsetMagnitude = std::hypot(e.offsetX, e.offsetY);
        e.offsetAngle = std::atan2(e.offsetY, e.offsetX) * 180.0 / CV_PI;

        const double semiMajor = 0.5 * std::max(e.outerDoubleEllipse.size.width, e.outerDoubleEllipse.size.height);
        calibration.look.board_span_px = semiMajor;
        calibration.look.ring_measured = static_cast<int>(ring_identity::Ring::Doubles);
        calibration.look.ring_reach_of_span = 1.0;
        calibration.look.traced_doubles = true;
        calibration.look.outer_points = e.validOuterPoints;
        calibration.look.inner_points = e.validInnerPoints;
        calibration.look.board_clipped = false;

        // The wires: the template's, along the bed edges, through the colour path's own fit.
        const wire_model::Plane plane = wire_model::planeOf(e.outerDoubleEllipse,
                                                            geometry_calibration::planeBullOf(calibration),
                                                            wire_processing::conicOfDoublesFor(calibration));
        std::vector<cv::Point2f> candidates;
        for (int k = 0; k < wire_model::kFold; k++)
        {
            const double t = k * 18.0 * CV_PI / 180.0;
            for (double r : {0.25, 0.45, 0.65, 0.85})
            {
                const cv::Point2d p = grey_fit::imageOf(fit.h, r * std::sin(t), -r * std::cos(t));
                candidates.push_back(cv::Point2f((float)p.x, (float)p.y));
            }
        }
        wire_processing::WireData &w = calibration.wires;
        w.camera_index = cameraIdx;
        w.fit_asked = true;
        w.fit_candidates = (int)candidates.size();
        if (plane.built)
        {
            const wire_model::Fit twenty = wire_model::fitTwentyFold(plane, candidates);
            w.fit_coherence = twenty.coherence;
            w.fit_inlier_fraction = twenty.inlierFraction;
            w.fit_trusted = twenty.built && twenty.coherence >= wire_model::minimumCoherence();
            if (w.fit_trusted)
            {
                const wire_model::Ring ring = wire_model::ringFrom(
                    plane, twenty, candidates, geometry_calibration::planeBullOf(calibration));
                w.fit_snapped = ring.snapped;
                w.wiresDetected = (int)ring.endpoints.size();
                for (const cv::Point2f &p : ring.endpoints)
                {
                    if (!w.wireEndpoints.add(p))
                    {
                        break;
                    }
                }
            }
        }
        w.isValid = w.readable();

        if (w.isValid)
        {
            orientation_processing::OrientationParams orientationParams;
            calibration.orientation =
                orientation_processing::processOrientation(frame, cv::Mat(), calibration, debugMode, orientationParams);
        }

        if (debugMode)
        {
            cv::Mat o = frame.clone();
            for (double r : {spec.bull25Radius, spec.innerTripleRadius, spec.outerTripleRadius, spec.innerDoubleRadius,
                             spec.outerDoubleRadius})
            {
                cv::ellipse(o, grey_fit::ringOf(fit, r), cv::Scalar(255, 0, 255), 1, cv::LINE_AA);
            }
            for (size_t i = 0; i < w.wireEndpoints.size(); i++)
            {
                cv::line(o, calibration.bullCenter, w.wireEndpoints[i], cv::Scalar(255, 0, 255), 1, cv::LINE_AA);
            }
            odfs::ensureDirectory("debug_frames/grey_fit");
            cv::imwrite("debug_frames/grey_fit/grey_fit_" + std::to_string(cameraIdx) + ".jpg", o);
        }
        return calibration;
    }
}
