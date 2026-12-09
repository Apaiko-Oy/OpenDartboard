#!/bin/bash
# turnaus#2097: the launcher's artefact fetch follows a GitHub release redirect to the asset
# host and asks that host as itself.
#
# WHY. On 2026-12-09 the club board read "The release could not be fetched: HTTP 403." at
# every look while curl on the same Pi fetched the same url. GitHub answers a release
# download with 302 to release-assets.githubusercontent.com and a signed Azure query. The
# first suspicion was that httplib breaks that redirect -- by carrying `Host: github.com`
# to the asset host, or by re-encoding the signed query. MEASURED, NOT SO: httplib 0.14.3
# restores the request it saved before writing Host (ClientImpl::handle_request,
# `req = req_save`), and v0.1.19's transport fetched the real v0.1.22 arm64 tarball, 200 and
# 2,515,151 bytes, from the gate PC (docs/rig.md, turnaus#2097). This tester pins that: a
# redirect of GitHub's shape, to another host, whose asset server refuses a foreign Host
# and a changed query, is fetched whole by the launcher's own code.
#
# PREDICTION, STATED FIRST. Against testers/i2097_server.py -- a redirector on 127.0.0.1
# answering 302 to a GitHub-shaped signed address on ANOTHER host (127.0.0.2), and an asset
# host there that answers 403 to any Host but its own and to a changed query -- through the
# launcher's own fetchArtefactOverHttp() and OD_UPDATE_ARTEFACT_BASE:
#
#   the tree    200, the good bytes whole, two requests: the redirector's, then the asset
#               host's with `Host: 127.0.0.2:8972` and the signed query intact
#   mutation    the artefact fetch stops following redirects (#1796's bug): it reads the
#               302 and the asset host is never asked
#
# One container, --network none (loopback is all it needs). It needs build/_deps for
# nlohmann/json and cpp-httplib. It ends on `exit`, never on an `echo` (#1463).
#
#   testers/i2097_check.sh
set -u
. "$(dirname "${BASH_SOURCE[0]}")/tester_paths.sh"

if [ ! -d "$OD_TREE_ROOT/build/_deps/nlohmann_json-src" ]; then
  echo "i2097_check: no $OD_TREE_ROOT/build/_deps -- configure a Linux build of this worktree first" >&2
  exit 2
fi

od_run "2097-check" --network none -v "$OD_TREE_ROOT":/app:ro -w /app "$OD_IMAGE" bash -c '
  set -u
  WORK=/tmp/i2097
  PORT=8971
  ASSET_HOST=127.0.0.2
  ASSET_PORT=8972
  DEPS="-I /app/build/_deps/nlohmann_json-src/include -I /app/build/_deps/httplib-src"
  rm -rf "$WORK" && mkdir -p "$WORK"
  head -c 300000 /dev/urandom > "$WORK/good.bin"

  # <label> <src>: compile the check against a tree and run it against a FRESH server.
  run() {
    g++ -O1 -std=c++17 -Wall -Wextra -Werror -I "$2" $DEPS /app/testers/i2097_redirect_check.cpp \
        -o "$WORK/check-$1" -lpthread || { echo "COMPILE_FAILED ($1)"; return 2; }
    : > "$WORK/access.log"
    python3 /app/testers/i2097_server.py "$PORT" "$ASSET_HOST" "$ASSET_PORT" "$WORK/good.bin" "$WORK/access.log" \
      > "$WORK/server-$1.out" 2>&1 &
    local server=$!
    sleep 1
    "$WORK/check-$1" "$PORT" "$ASSET_HOST:$ASSET_PORT" "$WORK/good.bin" "$WORK/access.log" < /dev/null
    local rc=$?
    kill "$server" 2> /dev/null; wait "$server" 2> /dev/null
    return $rc
  }

  echo "==== the tree as it is ===="
  run tree /app/src
  RC=$?
  echo "TREE_RC=$RC"

  echo
  echo "==== mutation: the artefact fetch does not follow a redirect ===="
  rm -rf "$WORK/src-follow" && cp -r /app/src "$WORK/src-follow"
  FILE="$WORK/src-follow/communication/http_transport.hpp" python3 -c "
import os
p = os.environ[\"FILE\"]
t = open(p, encoding=\"utf-8\").read()
gone = \"        client.set_follow_location(follow_redirects);\n\"
assert t.count(gone) == 1, \"the mutation does not find its text exactly once\"
open(p, \"w\", encoding=\"utf-8\").write(t.replace(gone, \"        client.set_follow_location(follow_redirects && false);\n\"))
" || { echo "MUTATION_FAILED"; exit 2; }
  run follow "$WORK/src-follow" > "$WORK/mutant-follow.out" 2>&1
  MRC=$?
  grep -E "^FAIL|log: assets" "$WORK/mutant-follow.out" | sed "s/^/     | /"
  if [ "$MRC" -eq 1 ]; then
    echo "MUTATION CAUGHT: follow (rc=$MRC, $(grep -c "^FAIL" "$WORK/mutant-follow.out") lines red)"
    CAUGHT=1
  else
    echo "MUTATION NOT CAUGHT: follow (rc=$MRC)"
    CAUGHT=0
  fi
  [ "$RC" -eq 0 ] && [ "$CAUGHT" -eq 1 ]
'
RC=$?
echo "CHECK_RC=$RC"
exit $RC
