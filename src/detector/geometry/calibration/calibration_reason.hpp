#pragma once
// turnaus#2096: why each camera failed to calibrate, as one word from the list the
// maintainer approved on 2026-12-09, for the heartbeat (turnaus#2090 is the server half and
// is built against exactly these words -- do not rename them).
//
//   NO_PICTURE        the camera gave no picture
//   NO_BOARD          no board in the picture, or far too much red and green to be one
//   BOARD_CUT_OFF     part of the board is outside the picture
//   BULL_NOT_FOUND    the bull was not found
//   RING_NOT_FOUND    the doubles ring was not found
//   WIRES_MISCOUNTED  more or fewer than 20 wires were found
//   WIRES_UNCERTAIN   the wires were found, but not certainly enough
//   OTHER             anything else
//
// WHERE THE REASON IS SET. At the point of refusal, and by nothing new: every refusal in
// geometry_calibration.cpp already writes its sentence with `board_sight::recordCameraFault`,
// first per camera wins, and the code that rescues a camera -- #1445's further looks, #2003's
// second reading, #2093's black-and-white reading -- either puts that record back as it was
// or leaves the camera calibrated. So the reason is READ from that record, here, and only for
// a camera whose final calibration does not see the board. A camera a later reading rescued
// has not failed whatever was recorded about it; a camera every reading refused keeps the
// first reason that stopped it, which is the colour reading's.
//
// This file is the whole mapping and nothing else, so the refusal paths are not touched.
// testers/i2096_check.sh holds it: every sentence a refusal can record, read off the source
// (a census of the `recordCameraFault` calls) and off board_look's own sentences, must map to
// a reason other than OTHER.

#include <map>
#include <string>
#include <vector>

namespace calibration_reason
{
    enum class Reason
    {
        NoPicture,
        NoBoard,
        BoardCutOff,
        BullNotFound,
        RingNotFound,
        WiresMiscounted,
        WiresUncertain,
        Other
    };

    /** The word the heartbeat sends. */
    inline const char *word(Reason r)
    {
        switch (r)
        {
        case Reason::NoPicture:
            return "NO_PICTURE";
        case Reason::NoBoard:
            return "NO_BOARD";
        case Reason::BoardCutOff:
            return "BOARD_CUT_OFF";
        case Reason::BullNotFound:
            return "BULL_NOT_FOUND";
        case Reason::RingNotFound:
            return "RING_NOT_FOUND";
        case Reason::WiresMiscounted:
            return "WIRES_MISCOUNTED";
        case Reason::WiresUncertain:
            return "WIRES_UNCERTAIN";
        default:
            return "OTHER";
        }
    }

    inline bool startsWith(const std::string &s, size_t at, const char *prefix)
    {
        return s.compare(at, std::string(prefix).size(), prefix) == 0;
    }

    /**
     * The reason a recorded refusal sentence names. The sentences are
     * `camera N did not calibrate: <what>` and, for a ring that was fitted on a camera that is
     * still not looking at a board, `camera N <board_look::refusal>`; `<what>` is read from its
     * opening words, never from the numbers and measurements after them.
     */
    inline Reason ofRefusal(const std::string &sentence)
    {
        size_t at = 0;
        if (startsWith(sentence, at, "camera"))
        {
            at += 6;
            while (at < sentence.size() && (sentence[at] == ' ' || (sentence[at] >= '0' && sentence[at] <= '9')))
            {
                at++;
            }
        }
        if (startsWith(sentence, at, "did not calibrate: "))
        {
            at += 19;
        }
        if (startsWith(sentence, at, "it "))
        {
            at += 3;
        }

        if (startsWith(sentence, at, "the wire stage could not place a board plane it trusts"))
            return Reason::WiresUncertain;
        if (startsWith(sentence, at, "the wire stage found"))
            return Reason::WiresMiscounted;
        if (startsWith(sentence, at, "the doubles ring could not be fitted"))
            return Reason::RingNotFound;
        if (startsWith(sentence, at, "the bull could not be found"))
            return Reason::BullNotFound;
        // turnaus#2093's refusal under OD_GREY_FIT=always, where the fit is the camera's only
        // method: its match against the board's black and white beds is under the limit.
        if (startsWith(sentence, at, "the black-and-white fit"))
            return Reason::NoBoard;
        if (startsWith(sentence, at, "there is no board in this frame"))
            return Reason::NoBoard;
        if (startsWith(sentence, at, "is not looking at a WHOLE dartboard"))
            return Reason::BoardCutOff;
        if (startsWith(sentence, at, "is not looking at the dartboard: no doubles ring could be traced"))
            return Reason::RingNotFound;
        if (startsWith(sentence, at, "is not looking at the dartboard"))
            return Reason::NoBoard;
        if (startsWith(sentence, at, "no frame to look at"))
            return Reason::NoPicture;
        return Reason::Other;
    }

    /** One camera's slot as calibration left it. */
    struct Slot
    {
        bool calibrated = false; // DartboardCalibration::sees_board
        bool no_frame = false;   // board_look's verdict is NoFrame, or there is no calibration at all
    };

    struct Failure
    {
        int camera = 0; // from 1
        Reason reason = Reason::Other;
    };

    /**
     * One entry per camera that failed, in camera order; empty when every camera calibrated.
     * `refusals` is `board_sight::cameraFaults()`: the first sentence recorded per 0-based
     * camera. A camera with a sentence gets that sentence's reason; one with none that gave
     * no frame is NO_PICTURE; anything else is OTHER.
     */
    inline std::vector<Failure> failures(const std::vector<Slot> &slots, const std::map<int, std::string> &refusals)
    {
        std::vector<Failure> out;
        for (size_t i = 0; i < slots.size(); i++)
        {
            if (slots[i].calibrated)
            {
                continue;
            }
            Failure f;
            f.camera = (int)i + 1;
            const auto said = refusals.find((int)i);
            if (said != refusals.end())
            {
                f.reason = ofRefusal(said->second);
            }
            else if (slots[i].no_frame)
            {
                f.reason = Reason::NoPicture;
            }
            out.push_back(f);
        }
        return out;
    }
}
