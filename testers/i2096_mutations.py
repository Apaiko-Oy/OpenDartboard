#!/usr/bin/env python3
# turnaus#2096: the mutations i2096_check.sh runs, as data, because their needles carry
# quotes that a shell string would have to escape twice. Each row is applied to a scratch
# copy of src/; the needle must occur exactly once before and not at all after.
#
#   python3 i2096_mutations.py list            -> one "name total label=n ..." line per row
#   python3 i2096_mutations.py apply NAME DIR  -> mutate DIR/src in place, rc 0 if it landed
import sys

ROWS = [
    # Part of the board outside the picture read as no board at all.
    ("cut_off_reads_no_board", "src/detector/geometry/calibration/calibration_reason.hpp",
     '        if (startsWith(sentence, at, "is not looking at a WHOLE dartboard"))\n'
     '            return Reason::BoardCutOff;\n',
     "",
     3, ["look:=2", "map:=1"]),
    # A seventh refusal planted with words no reason names: the census must see it.
    ("unmapped_site", "src/detector/geometry/calibration/geometry_calibration.cpp",
     "            return calibration; // ellipses.hasValidDoubles stays false, so the board fails\n",
     '            board_sight::recordCameraFault(cameraIdx, "camera " + to_string(cameraIdx + 1) +\n'
     '                                     " did not calibrate: the picture was too blurry");\n'
     "            return calibration; // ellipses.hasValidDoubles stays false, so the board fails\n",
     2, ["census:=2"]),
    # A camera a later reading rescued is reported as failed.
    ("rescued_counts", "src/detector/geometry/calibration/calibration_reason.hpp",
     "            if (slots[i].calibrated)\n            {\n                continue;\n            }\n",
     "",
     6, ["first:=1", "rescue:=5"]),
    # The last refusal recorded wins instead of the first.
    ("last_wins", "src/utils/board_sight.hpp",
     "cameraFaults().emplace(camera, detail);",
     "cameraFaults()[camera] = detail;",
     1, ["first:=1"]),
    # A camera that gave no frame and recorded nothing is OTHER instead of NO_PICTURE.
    ("no_frame_is_other", "src/detector/geometry/calibration/calibration_reason.hpp",
     "            else if (slots[i].no_frame)\n            {\n                f.reason = Reason::NoPicture;\n            }\n",
     "",
     1, ["rescue:=1"]),
    # No request is sent as an empty string instead of null.
    ("request_not_null", "src/communication/beat_body.hpp",
     'std::string("null")',
     'std::string("\\"\\"")',
     2, ["body:=2"]),
]


def main():
    if sys.argv[1] == "list":
        for name, _, _, _, total, labels in ROWS:
            print(name, total, " ".join(labels))
        return 0
    name, root = sys.argv[2], sys.argv[3]
    for row in ROWS:
        if row[0] != name:
            continue
        path = root + "/" + row[1]
        s = open(path).read()
        before = s.count(row[2])
        s = s.replace(row[2], row[3])
        after = s.count(row[2]) if row[3].find(row[2]) < 0 else s.count(row[2]) - s.count(row[3])
        open(path, "w").write(s)
        print("mutation in %s: needle found %d time(s) before, %d after" % (path, before, after))
        return 0 if (before == 1 and after == 0) else 1
    print("no mutation named", name)
    return 2


sys.exit(main())
