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
# THE CAUSE, MEASURED 2026-12-11. The first look missed it: httplib 0.14.3's own redirect
# writes rscd's `+` as %2B, and Azure, asked on a cold Fastly cache, refuses that with 403
# AuthenticationFailed, "Signature did not match"; a cache HIT hid it. The transport now
# follows a redirect itself and sends each Location verbatim (http_transport.hpp,
# getFollowingVerbatim). Before that fix this tester read status=403 and four lines red.
#
# PREDICTION, STATED FIRST. Against testers/i2097_server.py -- a redirector on 127.0.0.1
# answering 302 to a GitHub-shaped signed address on ANOTHER host (127.0.0.2), and an asset
# host there that answers 403 to any Host but its own and, as Azure does, to any query that
# is not byte for byte the signed one, %2B for `+` included -- through the launcher's own
# fetchArtefactOverHttp() and OD_UPDATE_ARTEFACT_BASE:
#
#   the tree    200, the good bytes whole, two requests: the redirector's, then the asset
#               host's with `Host: 127.0.0.2:8972` and the signed query byte for byte
#   follow      the transport stops following the Location (#1796's bug): it reads the
#               302 and the asset host is never asked
#   encode      url encoding back on for a followed hop (#2097's bug): the asset host is
#               asked with %2B and answers 403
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

  # <label> <python find> <python replace>: one text, found exactly once, replaced; the
  # check run against the mutant must go red (rc=1).
  CAUGHT_ALL=1
  mutate() {
    echo
    echo "==== mutation: $1 ===="
    rm -rf "$WORK/src-$1" && cp -r /app/src "$WORK/src-$1"
    FILE="$WORK/src-$1/communication/http_transport.hpp" GONE="$2" NEW="$3" python3 -c "
import os
p = os.environ[\"FILE\"]
t = open(p, encoding=\"utf-8\").read()
gone, new = os.environ[\"GONE\"], os.environ[\"NEW\"]
assert t.count(gone) == 1, \"the mutation does not find its text exactly once\"
open(p, \"w\", encoding=\"utf-8\").write(t.replace(gone, new))
" || { echo "MUTATION_FAILED ($1)"; CAUGHT_ALL=0; return; }
    run "$1" "$WORK/src-$1" > "$WORK/mutant-$1.out" 2>&1
    local mrc=$?
    grep -E "^FAIL|log: assets|status=" "$WORK/mutant-$1.out" | cut -c1-200 | sed "s/^/     | /"
    if [ "$mrc" -eq 1 ]; then
      echo "MUTATION CAUGHT: $1 (rc=$mrc, $(grep -c "^FAIL" "$WORK/mutant-$1.out") lines red)"
    else
      echo "MUTATION NOT CAUGHT: $1 (rc=$mrc)"
      CAUGHT_ALL=0
    fi
  }

  mutate follow '"'"'                hop = nextHop(hop, res->get_header_value("Location"));
                continue;
'"'"' '"'"'                (void)0;
'"'"'
  mutate encode '"'"'            client.set_url_encode(false);
'"'"' '"'"'            client.set_url_encode(true);
'"'"'
  [ "$RC" -eq 0 ] && [ "$CAUGHT_ALL" -eq 1 ]
'
RC=$?
echo "CHECK_RC=$RC"
exit $RC
