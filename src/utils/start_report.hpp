#pragma once
// turnaus#2096: how this start of the program went, kept for the heartbeat. Written by the
// start-up (main.cpp, scorer.cpp, geometry_detector.cpp) and read on the beat thread, so
// every access is under one mutex. board_sight's shape: process-wide, never destroyed.
//
//   start          a ULID made the first time anything asks, which main() does before the
//                  client starts, so it is the same on every beat of this run and new on
//                  the next. Nothing writes it to disk: a restart is a new start.
//   startRequest   the reference of the recalibration request this start answers --
//                  turnaus#1929's marker, which the stopping run writes to
//                  cache/recalibration_asked.txt and this start reads and removes.
//   calibration    MEASURED (looked at the board), REUSED (--reuse-calibration's cache), or
//                  NOT_ATTEMPTED (the cameras did not open, or a held geometry fault refused
//                  to calibrate). Unknown -- omitted from the beat -- until one of those.
//   calibrationMs  from the start of the settle wait (turnaus#2092) to the end of the
//                  detector's initialize, on the board's steady clock. The wait is part of
//                  calibrating: it is the time a board is up and not yet able to see.
//   calibrationFailures  calibration_reason's words, once it has finished.

#include <chrono>
#include <cstdint>
#include <mutex>
#include <random>
#include <string>
#include <vector>

#include "communication/beat_body.hpp"

namespace start_report
{
    /**
     * A ULID (https://github.com/ulid/spec): 48 bits of milliseconds since the epoch then 80
     * random bits, as 26 characters of Crockford's base32. Pure over its inputs.
     */
    inline std::string ulid(uint64_t ms, uint64_t random_high16, uint64_t random_low64)
    {
        static const char *kAlphabet = "0123456789ABCDEFGHJKMNPQRSTVWXYZ";
        // 128 bits: [ms:48][rand:80], read 5 bits at a time from the top; 130 bits of slots,
        // so the first character carries the top 3 bits only.
        const uint64_t hi = (ms << 16) | (random_high16 & 0xFFFF); // top 64 bits
        const uint64_t lo = random_low64;                          // bottom 64 bits
        std::string out(26, '0');
        for (int c = 25; c >= 0; c--)
        {
            const int bit = (25 - c) * 5; // the lowest bit of this character, counted from bit 0
            uint64_t v;
            if (bit + 5 <= 64)
                v = (lo >> bit) & 31;
            else if (bit >= 64)
                v = (hi >> (bit - 64)) & 31;
            else
                v = ((lo >> bit) | (hi << (64 - bit))) & 31;
            out[c] = kAlphabet[v];
        }
        return out;
    }

    struct State
    {
        std::mutex lock;
        beat_body::Start start;
        bool began = false;
        std::chrono::steady_clock::time_point began_at;
    };

    inline State &state()
    {
        static State *s = new State(); // owned for the life of the process, board_sight's reason
        return *s;
    }

    /** This run's ULID, made on the first call. */
    inline std::string start()
    {
        State &s = state();
        std::lock_guard<std::mutex> hold(s.lock);
        if (s.start.start.empty())
        {
            std::random_device device;
            std::mt19937_64 rng(((uint64_t)device() << 32) ^ device() ^
                                (uint64_t)std::chrono::steady_clock::now().time_since_epoch().count());
            const uint64_t ms = (uint64_t)std::chrono::duration_cast<std::chrono::milliseconds>(
                                    std::chrono::system_clock::now().time_since_epoch())
                                    .count();
            s.start.start = ulid(ms, rng(), rng());
        }
        return s.start.start;
    }

    inline void answers(const std::string &reference)
    {
        State &s = state();
        std::lock_guard<std::mutex> hold(s.lock);
        s.start.start_request = reference;
    }

    /** Calibration begins now: the clock calibrationMs is read on starts here. */
    inline void calibrationBegins()
    {
        State &s = state();
        std::lock_guard<std::mutex> hold(s.lock);
        s.began = true;
        s.began_at = std::chrono::steady_clock::now();
    }

    /** The detector says what kind of calibration this was and which cameras failed. */
    inline void calibrationWas(const std::string &kind, const std::vector<beat_body::CameraFailure> &failures)
    {
        State &s = state();
        std::lock_guard<std::mutex> hold(s.lock);
        s.start.calibration = kind;
        s.start.failures = failures;
    }

    /** Calibration has finished: stamp how long it took. A kind nobody stated is MEASURED. */
    inline void calibrationFinished()
    {
        State &s = state();
        std::lock_guard<std::mutex> hold(s.lock);
        if (s.start.calibration.empty())
        {
            s.start.calibration = "MEASURED";
        }
        s.start.finished = true;
        s.start.calibration_ms =
            s.began ? (long long)std::chrono::duration_cast<std::chrono::milliseconds>(
                          std::chrono::steady_clock::now() - s.began_at)
                          .count()
                    : 0;
    }

    /** This start will not calibrate at all. */
    inline void calibrationNotAttempted()
    {
        State &s = state();
        std::lock_guard<std::mutex> hold(s.lock);
        s.start.calibration = "NOT_ATTEMPTED";
        s.start.finished = false;
        s.start.failures.clear();
    }

    inline beat_body::Start snapshot()
    {
        (void)start();
        State &s = state();
        std::lock_guard<std::mutex> hold(s.lock);
        return s.start;
    }
}
