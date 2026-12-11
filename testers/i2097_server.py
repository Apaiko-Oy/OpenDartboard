"""turnaus#2097: a release host and an asset host, shaped like GitHub's since 2026-12.

  i2097_server.py <redirector port> <asset host> <asset port> <good bytes file> <access log>

THE REDIRECTOR (127.0.0.1:<redirector port>) is github.com: a GET for any path answers 302
with a Location on ANOTHER HOST -- http://<asset host>:<asset port>/... -- carrying a query
of the shape release-assets.githubusercontent.com is handed today: an Azure SAS (`sp`, `sv`,
`se` with %3A, `rscd` with a literal `+` and %3B/%3D, `sig` with %2B and %3D), a `jwt`, and
`response-content-disposition` with %20.

THE ASSET HOST (<asset host>:<asset port>) is release-assets.githubusercontent.com. It
answers 200 with the good bytes only when the request names it in `Host`; any other Host is
a request for somebody else's site. It answers 403 AuthenticationFailed, as Azure does, when
the query is not byte for byte the one it signed -- and that INCLUDES rscd's literal `+`
sent as %2B. #2097's first look measured the real host taking %2B (206 with curl, 200
through v0.1.19's transport), and that was a Fastly cache HIT answering without asking
Azure. On a cold asset Azure itself answers, and it refuses %2B: measured 2026-12-11 from
the gate PC, `%2B` 403 AuthenticationFailed "Signature did not match" with X-Cache MISS,MISS
twice in a row, `+` 206, then `%2B` 206 with X-Cache MISS,HIT. This stub is the cold edge.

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
        elif self.path != SIGNED:
            record("assets", 403, host, self.path)
            answer(self, 403, b"<Error><Code>AuthenticationFailed</Code>"
                   b"<AuthenticationErrorDetail>Signature did not match.</AuthenticationErrorDetail></Error>",
                   [("x-ms-error-code", "AuthenticationFailed")])
        else:
            record("assets", 200, host, self.path)
            answer(self, 200, good)

    def log_message(self, *args):
        pass


def serve(address, handler):
    http.server.ThreadingHTTPServer(address, handler).serve_forever()


threading.Thread(target=serve, args=(("127.0.0.1", redirector_port), Redirector), daemon=True).start()
serve((asset_host, asset_port), Assets)
