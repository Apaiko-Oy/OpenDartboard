"""turnaus#2097: a release host and an asset host, shaped like GitHub's since 2026-12.

  i2097_server.py <redirector port> <asset host> <asset port> <good bytes file> <access log>

THE REDIRECTOR (127.0.0.1:<redirector port>) is github.com: a GET for any path answers 302
with a Location on ANOTHER HOST -- http://<asset host>:<asset port>/... -- carrying a query
of the shape release-assets.githubusercontent.com is handed today: an Azure SAS (`sp`, `sv`,
`se` with %3A, `rscd` with a literal `+` and %3B/%3D, `sig` with %2B and %3D), a `jwt`, and
`response-content-disposition` with %20.

THE ASSET HOST (<asset host>:<asset port>) is release-assets.githubusercontent.com. It
answers 200 with the good bytes only when the request names it in `Host`; any other Host is
a request for somebody else's site, and it answers 403 the way the real host answered the
club board. It answers 403 too when the query is not, byte for byte, the one it signed --
except that rscd's literal `+` sent as %2B is taken, because the real host takes it
(measured on 2026-12-09: 206 either way with curl, 200 through v0.1.19's transport).

ONE LINE PER REQUEST goes to the access log before it is answered:
  `<listener> <status> host=<Host header> <request target>`
"""
import http.server
import sys
import threading

redirector_port, asset_host, asset_port = int(sys.argv[1]), sys.argv[2], int(sys.argv[3])
good = open(sys.argv[4], "rb").read()
log_path = sys.argv[5]
lock = threading.Lock()

ASSET_PATH = "/github-production-release-asset/1370575082/d5712baf-56b6-4546-9745-653b227378cf"
QUERY = (
    "sp=r&sv=2018-11-09&sr=b&spr=https&se=2026-12-09T13%3A13%3A49Z"
    "&rscd=attachment%3B+filename%3Dopendartboard-0.1.22-linux-arm64.tar.gz"
    "&rsct=application%2Foctet-stream&skoid=96c2d410-5711-43a1-aedd-ab1947aa7ab0"
    "&sig=Zm9vYmFy%2Bc2lnbmF0dXJl%2Fx%3D"
    "&jwt=eyJhbGciOiJIUzI1NiJ9.eyJpc3MiOiJnaXRodWIuY29tIn0.c2lnbmF0dXJl"
    "&response-content-disposition=attachment%3B%20filename%3Dopendartboard-0.1.22-linux-arm64.tar.gz"
    "&response-content-type=application%2Foctet-stream"
)
SIGNED = ASSET_PATH + "?" + QUERY
# What httplib 0.14.3 really sends: its encode_url writes the literal `+` in rscd as %2B.
# The real host accepts that (curl and the v0.1.19 transport, 2026-12-09: 206 and 200).
SIGNED_PLUS_ENCODED = SIGNED.replace("attachment%3B+", "attachment%3B%2B")
OWN_HOST = "%s:%d" % (asset_host, asset_port)


def record(listener, status, host, target):
    with lock:
        with open(log_path, "a") as log:
            log.write("%s %d host=%s %s\n" % (listener, status, host, target))


def answer(handler, status, body, extra=()):
    handler.send_response(status)
    for k, v in extra:
        handler.send_header(k, v)
    handler.send_header("Content-Length", str(len(body)))
    handler.end_headers()
    handler.wfile.write(body)


class Redirector(http.server.BaseHTTPRequestHandler):
    def do_GET(self):
        record("redirector", 302, self.headers.get("Host", ""), self.path)
        answer(self, 302, b"", [("Location", "http://%s%s" % (OWN_HOST, SIGNED))])

    def log_message(self, *args):
        pass


class Assets(http.server.BaseHTTPRequestHandler):
    def do_GET(self):
        host = self.headers.get("Host", "")
        if host != OWN_HOST:
            record("assets", 403, host, self.path)
            answer(self, 403, b"wrong Host: this is not the site that was named\n")
        elif self.path not in (SIGNED, SIGNED_PLUS_ENCODED):
            record("assets", 403, host, self.path)
            answer(self, 403, b"AuthenticationFailed: the signed query was changed\n")
        else:
            record("assets", 200, host, self.path)
            answer(self, 200, good)

    def log_message(self, *args):
        pass


def serve(address, handler):
    http.server.ThreadingHTTPServer(address, handler).serve_forever()


threading.Thread(target=serve, args=(("127.0.0.1", redirector_port), Redirector), daemon=True).start()
serve((asset_host, asset_port), Assets)
