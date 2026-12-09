// turnaus#2096: why each camera failed to calibrate, and how the start went, held pure.
//
// Each assertion's label is what i2096_check.sh's mutations predict red:
//
//   census:  every `recordCameraFault` call in geometry_calibration.cpp (the file is argv[1])
//            -- there are exactly seven since turnaus#2093 -- records a sentence that maps to a reason other than
//            OTHER; the two whose words are board_look's own are held by `look:`
//   look:    board_look's refusal sentences, built from Evidence, in both shapes they are
//            recorded in, map to their reason
//   frame:   (only under OD_LOOK=frame) the pre-#1392 single test's sentence maps to NO_BOARD
//   map:     each sentence as geometry_calibration.cpp writes it maps to its reason
//   words:   the eight words are exactly the approved list
//   first:   a camera refused twice keeps the first reason (board_sight is first-wins)
//   rescue:  a camera that calibrated in the end is not a failure whatever was recorded; a
//            refused camera gets its sentence's reason; a camera with no frame and no
//            sentence is NO_PICTURE; every camera calibrated is an empty list
//   body:    the beat's exact bytes with each state of the start report, and the old body
//            when there is none
//   ulid:    26 characters of Crockford base32, the time in the first ten, ordered by time
//   start:   this run's start is made once and stays
//
//   compiled by i2096_check.sh against the tree and against mutated scratch copies.

#include <fstream>
#include <iostream>
#include <map>
#include <sstream>
#include <string>
#include <vector>

#include "communication/beat_body.hpp"
#include "detector/geometry/calibration/board_look.hpp"
#include "detector/geometry/calibration/calibration_reason.hpp"
#include "utils/board_sight.hpp"
#include "utils/start_report.hpp"

using namespace calibration_reason;

static int fails = 0;

static void say(bool ok, const std::string &what)
{
    std::cout << (ok ? "OK   " : "FAIL ") << what << std::endl;
    if (!ok)
    {
        fails++;
    }
}

static void expect(const std::string &label, const std::string &sentence, Reason want)
{
    const Reason got = ofRefusal(sentence);
    say(got == want, label + " " + word(want) + " <- \"" + sentence.substr(0, 90) + "...\" (got " + word(got) + ")");
}

// The string literals of one call, joined, with everything that is not a literal dropped.
static std::string literalsOf(const std::string &call)
{
    std::string out;
    bool in = false;
    for (size_t i = 0; i < call.size(); i++)
    {
        const char c = call[i];
        if (!in && c == '"')
        {
            in = true;
            continue;
        }
        if (in && c == '\\' && i + 1 < call.size())
        {
            out += call[++i];
            continue;
        }
        if (in && c == '"')
        {
            in = false;
            continue;
        }
        if (in)
        {
            out += c;
        }
    }
    return out;
}

static void census(const char *path)
{
    std::ifstream file(path);
    std::stringstream text;
    text << file.rdbuf();
    const std::string src = text.str();
    say(!src.empty(), std::string("census: read ") + path);

    const std::string needle = "board_sight::recordCameraFault(";
    int sites = 0, mapped = 0, looks = 0;
    for (size_t at = src.find(needle); at != std::string::npos; at = src.find(needle, at + 1))
    {
        sites++;
        // The call runs to the parenthesis that closes it.
        size_t i = at + needle.size();
        int depth = 1;
        bool quoted = false;
        for (; i < src.size() && depth > 0; i++)
        {
            if (src[i] == '\\' && quoted)
            {
                i++;
                continue;
            }
            if (src[i] == '"')
                quoted = !quoted;
            else if (!quoted && src[i] == '(')
                depth++;
            else if (!quoted && src[i] == ')')
                depth--;
        }
        const std::string words = literalsOf(src.substr(at, i - at));
        // board_look's own sentence follows: "camera N did not calibrate: it " + why, or
        // "camera N " + why with nothing else literal.
        if (words == "camera  did not calibrate: it " || words == "camera  ")
        {
            looks++;
            continue;
        }
        // Every branch of a ternary is a "did not calibrate:" of its own; each must map.
        bool all = true;
        std::string each;
        const std::string mark = "did not calibrate: ";
        for (size_t k = words.find(mark); k != std::string::npos; k = words.find(mark, k + 1))
        {
            const Reason r = ofRefusal("camera 1 " + words.substr(k));
            each += std::string(each.empty() ? "" : ", ") + word(r);
            all = all && r != Reason::Other;
        }
        all = all && !each.empty();
        if (all)
            mapped++;
        say(all, "census: site " + std::to_string(sites) + " \"" + words.substr(0, 80) + "...\" maps to " +
                     (each.empty() ? std::string("nothing") : each));
    }
    say(sites == 7, "census: " + std::to_string(sites) + " recordCameraFault calls in geometry_calibration.cpp, "
                    "and seven are mapped -- a new refusal must be given a reason here");
    say(looks == 2 && mapped == 5, "census: " + std::to_string(mapped) + " map by their own words and " +
                                       std::to_string(looks) + " by board_look's (wanted 5 and 2)");
}

static board_look::Evidence frameOf()
{
    board_look::Evidence e;
    e.frame_cols = 1280;
    e.frame_rows = 720;
    e.frame_pixels = 1280 * 720;
    return e;
}

int main(int argc, char **argv)
{
    if (board_look::measuredAgainstTheFrame())
    {
        board_look::Evidence e = frameOf();
        e.red_green_pixels = e.frame_pixels / 2;
        const std::string why = board_look::refusal(e);
        say(board_look::verdict(e) == board_look::Refused::TooMuchRedGreen, "frame: OD_LOOK=frame refuses on red and green");
        expect("frame:", "camera 3 did not calibrate: it " + why, Reason::NoBoard);
        std::cout << "FAILURES: " << fails << std::endl;
        return fails == 0 ? 0 : 1;
    }

    census(argc > 1 ? argv[1] : "src/detector/geometry/calibration/geometry_calibration.cpp");

    // ---- look: board_look's sentences, in both recorded shapes --------------------------
    {
        struct Case
        {
            const char *name;
            board_look::Evidence e;
            board_look::Refused verdict;
            Reason want;
        };
        std::vector<Case> cases;
        {
            board_look::Evidence e = frameOf();
            e.red_green_pixels = (int)(e.frame_pixels * 0.9);
            cases.push_back({"flooded", e, board_look::Refused::FloodedFrame, Reason::NoBoard});
        }
        {
            board_look::Evidence e = frameOf();
            e.red_green_pixels = 20000;
            e.board_clipped = true;
            cases.push_back({"clipped", e, board_look::Refused::BoardClipped, Reason::BoardCutOff});
        }
        {
            board_look::Evidence e = frameOf();
            e.red_green_pixels = 20000;
            cases.push_back({"ring not traced", e, board_look::Refused::RingNotTraced, Reason::RingNotFound});
        }
        {
            board_look::Evidence e = frameOf();
            e.red_green_pixels = 20000;
            e.traced_doubles = true;
            e.board_span_px = 100.0;
            e.ring_pixels = 30000; // a disc of 100 px is 31,416 px: a filled blob
            cases.push_back({"ring colour", e, board_look::Refused::TooMuchRingColour, Reason::NoBoard});
        }
        {
            board_look::Evidence e; // no frame at all
            cases.push_back({"no frame", e, board_look::Refused::NoFrame, Reason::NoPicture});
        }
        for (const Case &c : cases)
        {
            say(board_look::verdict(c.e) == c.verdict, std::string("look: the ") + c.name + " evidence is that verdict");
            const std::string why = board_look::refusal(c.e);
            expect("look:", "camera 2 did not calibrate: it " + why, c.want);
            expect("look:", "camera 2 " + why, c.want);
        }
    }

    // ---- map: each sentence as geometry_calibration.cpp writes it ----------------------
    expect("map:", "camera 1 did not calibrate: there is no board in this frame -- no red or green region", Reason::NoBoard);
    expect("map:", "camera 1 did not calibrate: the bull could not be found -- 0 candidates", Reason::BullNotFound);
    expect("map:", "camera 1 did not calibrate: the black-and-white fit's match is 0.412", Reason::NoBoard);
    expect("map:", "camera 1 did not calibrate: the doubles ring could not be fitted -- 120 rays traced, 33 gave a boundary point", Reason::RingNotFound);
    expect("map:", "camera 1 did not calibrate: the wire stage could not place a board plane it trusts (coherence 0.000000)", Reason::WiresUncertain);
    expect("map:", "camera 1 did not calibrate: the wire stage found 22 wire boundaries where a board has 20", Reason::WiresMiscounted);
    expect("map:", "camera 1 did not calibrate: the wire stage found 9 of the 20 wire boundaries a board has", Reason::WiresMiscounted);
    expect("map:", "camera 12 did not calibrate: it is not looking at a WHOLE dartboard: the coloured region", Reason::BoardCutOff);
    expect("map:", "the cameras did not open (tried: /dev/video0)", Reason::Other);

    // ---- words --------------------------------------------------------------------------
    {
        const std::vector<std::pair<Reason, std::string>> approved = {
            {Reason::NoPicture, "NO_PICTURE"},           {Reason::NoBoard, "NO_BOARD"},
            {Reason::BoardCutOff, "BOARD_CUT_OFF"},      {Reason::BullNotFound, "BULL_NOT_FOUND"},
            {Reason::RingNotFound, "RING_NOT_FOUND"},    {Reason::WiresMiscounted, "WIRES_MISCOUNTED"},
            {Reason::WiresUncertain, "WIRES_UNCERTAIN"}, {Reason::Other, "OTHER"}};
        bool all = true;
        for (const auto &a : approved)
        {
            all = all && a.second == word(a.first);
        }
        say(all, "words: the eight words are the list approved on 2026-12-09");
    }

    // ---- first --------------------------------------------------------------------------
    {
        board_sight::cameraFaults().clear();
        board_sight::recordCameraFault(1, "camera 2 did not calibrate: the bull could not be found -- first");
        board_sight::recordCameraFault(1, "camera 2 did not calibrate: the wire stage found 9 of the 20 -- later");
        std::vector<Slot> slots(3);
        slots[0].calibrated = true;
        slots[2].calibrated = true;
        const std::vector<Failure> f = calibration_reason::failures(slots, board_sight::cameraFaults());
        say(f.size() == 1 && f[0].camera == 2 && f[0].reason == Reason::BullNotFound,
            "first: a camera refused twice keeps the first reason: " +
                (f.empty() ? std::string("none") : std::string(word(f[0].reason))));
        board_sight::cameraFaults().clear();
    }

    // ---- rescue -------------------------------------------------------------------------
    {
        std::map<int, std::string> said;
        said[0] = "camera 1 did not calibrate: it is not looking at a WHOLE dartboard: ...";
        said[1] = "camera 2 did not calibrate: the doubles ring could not be fitted -- ...";
        std::vector<Slot> slots(4);
        slots[0].calibrated = true; // rescued by a later look: a sentence, and calibrated
        slots[1].calibrated = false;
        slots[2].no_frame = true;   // no frame, no sentence
        slots[3].calibrated = false; // refused with nothing recorded
        const std::vector<Failure> f = calibration_reason::failures(slots, said);
        say(f.size() == 3 && f[0].camera == 2, "rescue: the rescued camera 1 is not a failure (" +
                                                   std::to_string(f.size()) + " failures)");
        say(f.size() == 3 && f[0].reason == Reason::RingNotFound, "rescue: camera 2 keeps its refusal's reason");
        say(f.size() == 3 && f[1].camera == 3 && f[1].reason == Reason::NoPicture, "rescue: camera 3 gave no picture");
        say(f.size() == 3 && f[2].camera == 4 && f[2].reason == Reason::Other, "rescue: camera 4 is OTHER");
        std::vector<Slot> whole(3);
        for (Slot &s : whole)
            s.calibrated = true;
        say(calibration_reason::failures(whole, said).empty(), "rescue: every camera calibrated is an empty list");
    }

    // ---- body ---------------------------------------------------------------------------
    {
        const std::string id = "01JEXAMPLE0000000000000000";
        beat_body::Census census{3, 2, 0};
        beat_body::Start s;
        s.start = id;
        const std::string none = beat_body::body("READY", "0.1.23", &census);
        say(none == "{\"condition\":\"READY\",\"version\":\"0.1.23\",\"cameras\":{\"fitted\":3,\"scoring\":2,\"dark\":0}}",
            "body: no start report is the body before turnaus#2096: " + none);
        const std::string early = beat_body::body("CALIBRATING", "0.1.23", nullptr, &s);
        say(early == "{\"condition\":\"CALIBRATING\",\"version\":\"0.1.23\",\"start\":\"" + id +
                         "\",\"startRequest\":null}",
            "body: while calibrating, start and a null startRequest: " + early);
        s.start_request = "01JREQUEST0000000000000000";
        s.calibration = "MEASURED";
        s.finished = true;
        s.calibration_ms = 8412;
        s.failures = {{1, "BOARD_CUT_OFF"}, {3, "WIRES_UNCERTAIN"}};
        const std::string done = beat_body::body("READY", "0.1.23", &census, &s);
        say(done == "{\"condition\":\"READY\",\"version\":\"0.1.23\",\"cameras\":{\"fitted\":3,\"scoring\":2,\"dark\":0},"
                    "\"start\":\"" + id + "\",\"startRequest\":\"01JREQUEST0000000000000000\","
                    "\"calibration\":\"MEASURED\",\"calibrationMs\":8412,\"calibrationFailures\":"
                    "[{\"camera\":1,\"reason\":\"BOARD_CUT_OFF\"},{\"camera\":3,\"reason\":\"WIRES_UNCERTAIN\"}]}",
            "body: finished, with a request and two failures: " + done);
        s.failures.clear();
        s.start_request.clear();
        const std::string clean = beat_body::body("READY", "0.1.23", &census, &s);
        say(clean.find("\"calibrationFailures\":[]}") != std::string::npos,
            "body: every camera calibrated is an empty list: " + clean);
        beat_body::Start n;
        n.start = id;
        n.calibration = "NOT_ATTEMPTED";
        const std::string blind = beat_body::body("ERROR", "0.1.23", nullptr, &n);
        say(blind == "{\"condition\":\"ERROR\",\"version\":\"0.1.23\",\"start\":\"" + id +
                         "\",\"startRequest\":null,\"calibration\":\"NOT_ATTEMPTED\"}",
            "body: NOT_ATTEMPTED has no time and no list: " + blind);
    }

    // ---- ulid ---------------------------------------------------------------------------
    {
        const std::string zero = start_report::ulid(0, 0, 0);
        const std::string one = start_report::ulid(1, 0, 0);
        const std::string max = start_report::ulid((1ULL << 48) - 1, 0xFFFF, ~0ULL);
        say(zero == "00000000000000000000000000", "ulid: zero is 26 noughts: " + zero);
        say(one == "00000000010000000000000000", "ulid: one millisecond is the tenth character: " + one);
        say(max == "7ZZZZZZZZZZZZZZZZZZZZZZZZZ", "ulid: the largest is 7Z...: " + max);
        const std::string a = start_report::ulid(1765280000000ULL, 0xFFFF, ~0ULL);
        const std::string b = start_report::ulid(1765280000001ULL, 0, 0);
        say(a.size() == 26 && a < b, "ulid: a later millisecond sorts after: " + a + " < " + b);
    }

    // ---- start --------------------------------------------------------------------------
    {
        const std::string first = start_report::start();
        const std::string again = start_report::start();
        bool alphabet = first.size() == 26;
        for (char c : first)
        {
            alphabet = alphabet && std::string("0123456789ABCDEFGHJKMNPQRSTVWXYZ").find(c) != std::string::npos;
        }
        say(alphabet && first == again && start_report::snapshot().start == first,
            "start: made once and the same on every ask: " + first);
    }

    std::cout << "FAILURES: " << fails << std::endl;
    return fails == 0 ? 0 : 1;
}
