set -u
# turnaus#2096: whether the board really SENDS how its start went, on the wire.
#
# Four starts of build/opendartboard against turnaus_stub.py, each read off the beats that
# arrived (the stub records `start_report`, the turnaus#2096 keys exactly as sent):
#
#   nocams  cameras that do not open      calibration NOT_ATTEMPTED, no calibrationMs, no list
#   whole   the shipped mocks             MEASURED once calibrated, calibrationMs > 0, a list
#   reuse   the same, --reuse-calibration REUSED, on the cache `whole` wrote
#   asked   the same, with a recalibration marker left as turnaus#1929's stopping run leaves
#           it -- startRequest is that reference, and the start MEASURES despite the flag
#
# Every start: one `start` on all its beats, a ULID, and a different one from every other
# start. The falsifier is the pure half's mutations (i2096_check.sh).

BIN=/app/build/opendartboard
MOCKS=/app/mocks/cam_1.mp4,/app/mocks/cam_2.mp4,/app/mocks/cam_3.mp4
NOWHERE=/run2096/no-such-camera-1.mp4,/run2096/no-such-camera-2.mp4,/run2096/no-such-camera-3.mp4
STUB_URL=http://127.0.0.1:8899
TRANSCRIPT=/run2096/transcript.jsonl
REFERENCE=01JREQUESTFROMTHEMARKINGPG

await() {
  local file="$1" needle="$2" limit="$3" i=0
  while [ $i -lt "$limit" ]; do
    grep -qaE "$needle" "$file" 2>/dev/null && { echo "$i"; return 0; }
    i=$((i + 1)); sleep 1
  done
  echo "TIMEOUT-$limit"; return 1
}

if [ ! -x $BIN ]; then
  echo "FAIL no $BIN -- build it (make build, or run testers/run_all.sh, which builds first)"
  exit 1
fi
NEWEST=$(find /app/src /app/CMakeLists.txt -newer $BIN 2>/dev/null | head -5)
if [ -n "$NEWEST" ]; then
  echo "FAIL $BIN is OLDER than the source it is supposed to be measuring:"
  echo "$NEWEST" | sed 's/^/       /'
  exit 1
fi

STUB_TRANSCRIPT=$TRANSCRIPT STUB_INTERVAL_SECONDS=3 STUB_SILENCE_SECONDS=60 STUB_SAMPLE_SECONDS=0 \
  python3 /app/testers/turnaus_stub.py > /run2096/stub.out 2> /run2096/stub.err &
STUB=$!
sleep 1
if ! kill -0 $STUB 2>/dev/null; then
  echo "FAIL the stub did not start"; sed 's/^/    /' /run2096/stub.err; exit 1
fi

mark() { wc -l < "$TRANSCRIPT" 2>/dev/null || echo 0; }

$BIN --pair 483920 --turnaus $STUB_URL --allow-plaintext > /run2096/pair.out 2> /run2096/pair.err
if [ $? -ne 0 ]; then
  echo "FAIL the board did not pair"; tail -10 /run2096/pair.err | sed 's/^/    /'
  kill $STUB 2>/dev/null; exit 1
fi

# Every beat in a slice, one JSON object per line: the condition and the start report.
beats() {
  python3 -c "
import json, sys
start, end = int(sys.argv[2]), int(sys.argv[3])
for n, line in enumerate(open(sys.argv[1])):
    if n < start or n >= end:
        continue
    try: r = json.loads(line)
    except ValueError: continue
    if r.get('event') not in ('beat', 'beat_refused'):
        continue
    print(json.dumps({'event': r.get('event'), 'condition': r.get('condition'),
                      'report': r.get('start_report')}))
" "$TRANSCRIPT" "$1" "$2"
}

phase() {
  local tag="$1" cams="$2" settle="$3" from to pid
  shift 3
  echo "=== $tag ==="
  from=$(mark)
  $BIN --cams "$cams" --width 1280 --height 720 "$@" \
    --turnaus $STUB_URL --allow-plaintext > /run2096/$tag.out 2> /run2096/$tag.err &
  pid=$!
  echo "$tag reached its verdict after $(await /run2096/$tag.out 'Scorer running with|BOARD FAULTED' 150)s"
  sleep "$settle"
  kill -TERM $pid 2>/dev/null; wait $pid 2>/dev/null
  to=$(mark)
  beats "$from" "$to" > /run2096/$tag.beats
  echo "    beats in this slice: $(wc -l < /run2096/$tag.beats); the last:"
  tail -1 /run2096/$tag.beats | sed 's/^/      /'
  grep -aE 'START |CALIBRATION (MEASURED|REUSED)|SETTLE' /run2096/$tag.out | sed 's/^/    log: /' | cut -c1-220
}

rm -rf /run2096/cache
phase nocams "$NOWHERE" 8
phase whole  "$MOCKS"   8
phase reuse  "$MOCKS"   8 --reuse-calibration
mkdir -p /run2096/cache
printf '%s\n%s\n%s\n' "$REFERENCE" "3 of 3 cameras" "no geometry held" > /run2096/cache/recalibration_asked.txt
phase asked  "$MOCKS"   8 --reuse-calibration

kill $STUB 2>/dev/null; wait $STUB 2>/dev/null

python3 - "$REFERENCE" <<'PY'
import json, re, sys
reference = sys.argv[1]
ulid = re.compile(r"^[0-9A-HJKMNP-TV-Z]{26}$")
failed = 0
def say(ok, what):
    global failed
    print(("OK   " if ok else "FAIL ") + what)
    failed += 0 if ok else 1

want = {"nocams": "NOT_ATTEMPTED", "whole": "MEASURED", "reuse": "REUSED", "asked": "MEASURED"}
starts = {}
for tag, kind in want.items():
    rows = [json.loads(l) for l in open("/run2096/%s.beats" % tag) if l.strip()]
    if not rows:
        say(False, "%s: no beat reached the stub" % tag)
        continue
    say(all(r["event"] == "beat" for r in rows), "%s: all %d beats accepted" % (tag, len(rows)))
    ids = {r["report"].get("start") for r in rows}
    say(len(ids) == 1 and all(i and ulid.match(i) for i in ids), "%s: one ULID start on every beat: %s" % (tag, sorted(map(str, ids))))
    starts[tag] = next(iter(ids))
    say(all("startRequest" in r["report"] for r in rows), "%s: every beat carries startRequest" % tag)
    request = reference if tag == "asked" else None
    say(all(r["report"].get("startRequest") == request for r in rows),
        "%s: startRequest is %s on every beat" % (tag, json.dumps(request)))
    last = rows[-1]["report"]
    say(last.get("calibration") == kind, "%s: the last beat says calibration %s (got %s)" % (tag, kind, last.get("calibration")))
    if kind == "NOT_ATTEMPTED":
        say("calibrationMs" not in last and "calibrationFailures" not in last,
            "%s: no calibrationMs and no calibrationFailures for a start that did not calibrate" % tag)
    else:
        ms = last.get("calibrationMs")
        say(isinstance(ms, int) and ms >= 0 and (kind == "REUSED" or ms > 0), "%s: calibrationMs %s" % (tag, ms))
        fl = last.get("calibrationFailures")
        ok = isinstance(fl, list) and all(set(f) == {"camera", "reason"} and f["reason"] in (
            "NO_PICTURE", "NO_BOARD", "BOARD_CUT_OFF", "BULL_NOT_FOUND", "RING_NOT_FOUND",
            "WIRES_MISCOUNTED", "WIRES_UNCERTAIN", "OTHER") for f in fl)
        say(ok, "%s: calibrationFailures is a list of {camera, reason}: %s" % (tag, json.dumps(fl)))
        before = [r for r in rows if "calibrationMs" not in r["report"]]
        say(all("calibrationFailures" not in r["report"] for r in before),
            "%s: no beat sends calibrationFailures before calibrationMs (%d beats before it finished)" % (tag, len(before)))
say(len(set(starts.values())) == len(starts) == 4, "every start has its own ULID: %s" % starts)
print("CHECK_RC=%d" % (1 if failed else 0))
sys.exit(1 if failed else 0)
PY
exit $?
