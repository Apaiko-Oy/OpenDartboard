#pragma once
// #822: one outbound POST, and the two ways this program is allowed to make one.
//
// The seam exists for the same reason capture.hpp's does (#802): the thing that differs
// between Linux and Windows is a library, not a policy, so the policy above it is written
// once. There are exactly two implementations and neither of them may block for longer
// than the timeouts stated here.
//
//   POSIX    httplib::Client, which the tree already fetches for the score server.
//            TLS where the build linked OpenSSL (CMake defines CPPHTTPLIB_OPENSSL_SUPPORT
//            wherever it finds one, #1798): the arm64 .deb and any Pi built from source
//            do, so a board can pair with an https:// Turnaus. Until #1798 no POSIX
//            build did, because od-amd64:bullseye -- the gate image -- has no
//            libssl-dev; that image still builds the variant without TLS, which cannot
//            speak it and says so by name.
//   Windows  WinHTTP. winhttp.dll is an in-box Windows DLL, so TLS costs the artefact
//            nothing -- no OpenSSL, no extra file, no redistributable. It always does
//            https, so every Windows build can pair.
//
// Which builds can pair, then: Windows always; POSIX exactly where `--version` prints
// "TLS: yes". docs/rig.md's Raspberry Pi section has the table.
//
// A transport that cannot do TLS refuses an https:// URL rather than downgrading it.
// That refusal is the point: a bearer token on a plaintext wire is the failure this
// whole file exists to make impossible to reach by accident.

#include "../utils/od_socket.hpp" // winsock2 before anything can pull in windows.h
#include <string>
#include <map>
#include <memory>

#ifdef _WIN32
#include <windows.h>
#include <winhttp.h>
#pragma comment(lib, "winhttp.lib")
#else
#include <httplib.h>
#endif

namespace odhttp
{
    struct Response
    {
        /** 0 means the request never reached a server: DNS, connect, timeout, TLS. */
        int status = 0;
        std::string body;
        /** Why status is 0. Never carries a request header, so never carries a token. */
        std::string transport_error;
        /**
         * #1259: the seconds a 429 names in `Retry-After`, or -1 when the answer named none.
         * Read because a person typing a pairing code is told how long to wait, and the
         * `api-pairing` limiter says it there and nowhere else. A response header, never a
         * request one, so still never a token.
         */
        int retry_after_s = -1;

        bool reached_a_server() const { return status != 0; }
    };

    struct Url
    {
        bool tls = false;
        std::string host;
        int port = 0;
        std::string path_prefix; // "" or "/something", never a trailing slash
        bool valid = false;
    };

    /** Split "https://host:port/prefix" without pulling a URL library in for it. */
    inline Url parseUrl(const std::string &url)
    {
        Url u;
        std::string rest;
        if (url.rfind("https://", 0) == 0)
        {
            u.tls = true;
            rest = url.substr(8);
        }
        else if (url.rfind("http://", 0) == 0)
        {
            u.tls = false;
            rest = url.substr(7);
        }
        else
        {
            return u;
        }
        size_t slash = rest.find('/');
        std::string authority = slash == std::string::npos ? rest : rest.substr(0, slash);
        if (slash != std::string::npos)
        {
            u.path_prefix = rest.substr(slash);
            while (!u.path_prefix.empty() && u.path_prefix.back() == '/')
            {
                u.path_prefix.pop_back();
            }
        }
        size_t colon = authority.rfind(':');
        if (colon != std::string::npos && authority.find(']') == std::string::npos)
        {
            u.host = authority.substr(0, colon);
            u.port = atoi(authority.c_str() + colon + 1);
        }
        else
        {
            u.host = authority;
            u.port = u.tls ? 443 : 80;
        }
        u.valid = !u.host.empty() && u.port > 0;
        return u;
    }

    /** True when this build can put a request on a TLS wire. */
    inline bool tlsAvailable()
    {
#ifdef _WIN32
        return true;
#else
#ifdef CPPHTTPLIB_OPENSSL_SUPPORT
        return true;
#else
        return false;
#endif
#endif
    }

    inline const char *transportName()
    {
#ifdef _WIN32
        return "winhttp";
#else
        return "httplib";
#endif
    }

#ifndef _WIN32
    // ------------------------------------------------------------------ redirects, verbatim
    //
    // turnaus#2097, MEASURED 2026-12-11. GitHub answers a release download with 302 to
    // release-assets.githubusercontent.com and an Azure SAS query whose `rscd` is
    // `attachment%3B+filename%3D...` -- a `+` that means a space, and the space is inside
    // what Azure signed. httplib 0.14.3's own redirect hands that query to encode_url(),
    // which writes the `+` as `%2B`: a literal plus, so the value Azure checks is
    // `attachment;+filename=...` and the signature does not match it. Azure answers 403
    // AuthenticationFailed, "Signature did not match". It is hidden whenever the asset is
    // in the Fastly cache in front of Azure, because a cache HIT never asks Azure: so the
    // first board to ask for a fresh release at a cold edge is refused, every retry is
    // refused the same way, and curl on the same board -- which sends the `+` -- succeeds
    // and warms the cache, after which the launcher's request succeeds too. Measured on a
    // cold asset from the gate PC: `%2B` 403 MISS,MISS (twice); `+` 206; `%2B` again 206
    // MISS,HIT. docs/rig.md, turnaus#2097, has the lines.
    //
    // So a followed redirect is followed HERE, and every hop's request target is sent byte
    // for byte as the Location named it: url encoding off, no decode, no re-encode. A
    // target this cannot send as it stands (a space, a control byte, a relative path) is a
    // transport error rather than a guess at what the server meant.

    const int kMostRedirects = 10;

    /** Where one hop goes: the connection, and the request target exactly as it will be sent. */
    struct Hop
    {
        bool tls = false;
        std::string host;
        int port = 0;
        std::string target;
        bool valid = false;
    };

    /** A target goes on the request line untouched, so it must already be one. */
    inline bool sendableVerbatim(const std::string &target)
    {
        if (target.empty() || target[0] != '/')
        {
            return false;
        }
        for (size_t i = 0; i < target.size(); i++)
        {
            const unsigned char c = static_cast<unsigned char>(target[i]);
            if (c <= 0x20 || c >= 0x7f)
            {
                return false;
            }
        }
        return true;
    }

    /** The hop a Location names, read against the hop that answered with it. */
    inline Hop nextHop(const Hop &from, std::string location)
    {
        Hop next;
        const size_t fragment = location.find('#');
        if (fragment != std::string::npos)
        {
            location.erase(fragment);
        }
        std::string rest;
        if (location.rfind("https://", 0) == 0)
        {
            next.tls = true;
            rest = location.substr(8);
        }
        else if (location.rfind("http://", 0) == 0)
        {
            rest = location.substr(7);
        }
        else if (location.rfind("//", 0) == 0)
        {
            next.tls = from.tls;
            rest = location.substr(2);
        }
        else if (!location.empty() && location[0] == '/')
        {
            next = from;
            next.target = location;
            next.valid = sendableVerbatim(next.target);
            return next;
        }
        else
        {
            return next; // a relative path: not guessed at
        }
        const size_t end = rest.find_first_of("/?");
        const std::string authority = rest.substr(0, end);
        next.target = end == std::string::npos ? std::string("/") : rest.substr(end);
        if (next.target[0] == '?')
        {
            next.target = "/" + next.target;
        }
        const size_t colon = authority.rfind(':');
        if (colon != std::string::npos && authority.find(']') == std::string::npos)
        {
            next.host = authority.substr(0, colon);
            next.port = atoi(authority.c_str() + colon + 1);
        }
        else
        {
            next.host = authority;
            next.port = next.tls ? 443 : 80;
        }
        next.valid = !next.host.empty() && authority.find('@') == std::string::npos && next.port > 0 &&
                     sendableVerbatim(next.target);
        return next;
    }

    /**
     * A GET that follows redirects itself, by the rule above. The caller's headers go to the
     * host the caller named and to no other: a redirect is somebody else's site.
     */
    inline Response getFollowingVerbatim(const Url &u, const std::string &path,
                                         const std::map<std::string, std::string> &headers,
                                         int connect_timeout_s, int read_timeout_s)
    {
        Response r;
        Hop hop;
        hop.tls = u.tls;
        hop.host = u.host;
        hop.port = u.port;
        hop.target = u.path_prefix + path;
        if (hop.target.empty())
        {
            hop.target = "/";
        }
        hop.valid = sendableVerbatim(hop.target);
        for (int redirects = 0;; redirects++)
        {
            if (!hop.valid)
            {
                r.transport_error = redirects == 0 ? "a request path this transport will not send as it stands"
                                                   : "a redirect to an address this transport will not send as it stands";
                return r;
            }
            if (hop.tls && !tlsAvailable())
            {
                r.transport_error = "this build has no TLS transport";
                return r;
            }
            httplib::Client client((hop.tls ? "https://" : "http://") + hop.host + ":" + std::to_string(hop.port));
            client.set_connection_timeout(connect_timeout_s, 0);
            client.set_read_timeout(read_timeout_s, 0);
            client.set_write_timeout(read_timeout_s, 0);
            client.set_keep_alive(false);
            client.set_follow_location(false);
            client.set_url_encode(false);
            httplib::Headers h;
            if (hop.tls == u.tls && hop.host == u.host && hop.port == u.port)
            {
                for (const auto &kv : headers)
                {
                    h.emplace(kv.first, kv.second);
                }
            }
            auto res = client.Get(hop.target.c_str(), h);
            if (!res)
            {
                r.transport_error = httplib::to_string(res.error());
                return r;
            }
            const int status = res->status;
            const bool redirect = status == 301 || status == 302 || status == 303 || status == 307 || status == 308;
            if (redirect && res->has_header("Location"))
            {
                if (redirects >= kMostRedirects)
                {
                    r.transport_error = "too many redirects";
                    return r;
                }
                hop = nextHop(hop, res->get_header_value("Location"));
                continue;
            }
            r.status = status;
            r.body = res->body;
            if (res->has_header("Retry-After"))
            {
                r.retry_after_s = atoi(res->get_header_value("Retry-After").c_str());
            }
            return r;
        }
    }
#endif

    /**
     * One request. Blocks for at most connect_timeout_s + read_timeout_s and never
     * longer; it is called only from a worker thread or from a one-shot command, never
     * from the scoring loop.
     *
     * `headers` may carry Authorization. Nothing in this function logs, and nothing in
     * it copies a header into Response.
     *
     * #1305 gave it a verb. It was `postJson` and had "POST" written into it in two
     * places; the update check reads a manifest, which is a GET of nobody's business at
     * an open address, and a second copy of this function to say so would have been a
     * second copy of the TLS refusal above it.
     */
    inline Response perform(const Url &u, const char *method, const std::string &path, const std::string &body,
                            const std::map<std::string, std::string> &headers,
                            int connect_timeout_s, int read_timeout_s, bool follow_redirects = false)
    {
        Response r;
        if (!u.valid)
        {
            r.transport_error = "malformed base url";
            return r;
        }
        if (u.tls && !tlsAvailable())
        {
            r.transport_error = "this build has no TLS transport";
            return r;
        }

#ifdef _WIN32
        // WinHTTP's own redirect policy follows a redirect except https -> http whatever
        // the caller asked (#1796); the flag decides only the POSIX client below.
        (void)follow_redirects;
        auto widen = [](const std::string &s)
        {
            std::wstring w(s.begin(), s.end());
            return w;
        };
        HINTERNET session = WinHttpOpen(L"OpenDartboard", WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY,
                                        WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0);
        if (!session)
        {
            r.transport_error = "WinHttpOpen failed";
            return r;
        }
        WinHttpSetTimeouts(session, connect_timeout_s * 1000, connect_timeout_s * 1000,
                           read_timeout_s * 1000, read_timeout_s * 1000);
        HINTERNET connection = WinHttpConnect(session, widen(u.host).c_str(), (INTERNET_PORT)u.port, 0);
        if (!connection)
        {
            WinHttpCloseHandle(session);
            r.transport_error = "WinHttpConnect failed";
            return r;
        }
        std::wstring wpath = widen(u.path_prefix + path);
        std::wstring wmethod = widen(std::string(method));
        HINTERNET request = WinHttpOpenRequest(connection, wmethod.c_str(), wpath.c_str(), nullptr,
                                               WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES,
                                               u.tls ? WINHTTP_FLAG_SECURE : 0);
        if (!request)
        {
            WinHttpCloseHandle(connection);
            WinHttpCloseHandle(session);
            r.transport_error = "WinHttpOpenRequest failed";
            return r;
        }
        std::string header_block = body.empty() ? std::string() : std::string("Content-Type: application/json\r\n");
        for (const auto &kv : headers)
        {
            header_block += kv.first + ": " + kv.second + "\r\n";
        }
        std::wstring wheaders = widen(header_block);
        BOOL sent = WinHttpSendRequest(request, header_block.empty() ? WINHTTP_NO_ADDITIONAL_HEADERS : wheaders.c_str(),
                                       header_block.empty() ? 0 : (DWORD)-1,
                                       (LPVOID)body.data(), (DWORD)body.size(),
                                       (DWORD)body.size(), 0);
        if (sent)
        {
            sent = WinHttpReceiveResponse(request, nullptr);
        }
        if (!sent)
        {
            r.transport_error = "WinHttp send/receive failed, GetLastError=" + std::to_string((unsigned long)GetLastError());
            WinHttpCloseHandle(request);
            WinHttpCloseHandle(connection);
            WinHttpCloseHandle(session);
            return r;
        }
        DWORD code = 0, code_size = sizeof(code);
        WinHttpQueryHeaders(request, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER,
                            WINHTTP_HEADER_NAME_BY_INDEX, &code, &code_size, WINHTTP_NO_HEADER_INDEX);
        r.status = (int)code;
        DWORD retry_after = 0, retry_after_size = sizeof(retry_after);
        if (WinHttpQueryHeaders(request, WINHTTP_QUERY_RETRY_AFTER | WINHTTP_QUERY_FLAG_NUMBER,
                                WINHTTP_HEADER_NAME_BY_INDEX, &retry_after, &retry_after_size, WINHTTP_NO_HEADER_INDEX))
        {
            r.retry_after_s = (int)retry_after;
        }
        for (;;)
        {
            DWORD available = 0;
            if (!WinHttpQueryDataAvailable(request, &available) || available == 0)
            {
                break;
            }
            std::string chunk(available, '\0');
            DWORD read = 0;
            if (!WinHttpReadData(request, &chunk[0], available, &read))
            {
                break;
            }
            chunk.resize(read);
            r.body += chunk;
        }
        WinHttpCloseHandle(request);
        WinHttpCloseHandle(connection);
        WinHttpCloseHandle(session);
        return r;
#else
        // #1798: the scheme decides the client. Under CPPHTTPLIB_OPENSSL_SUPPORT an
        // https:// address constructs httplib's TLS client, which verifies the server
        // against the system's certificate store; without it the https:// case was
        // refused above and only http:// reaches here.
        //
        // turnaus#2097: a GET that follows redirects is getFollowingVerbatim()'s, because
        // httplib's own redirect re-encodes a signed query and GitHub's asset host refuses
        // it (above). The one caller that asks is the launcher's artefact fetch.
        if (follow_redirects && std::string(method) == "GET")
        {
            return getFollowingVerbatim(u, path, headers, connect_timeout_s, read_timeout_s);
        }
        httplib::Client client((u.tls ? "https://" : "http://") + u.host + ":" + std::to_string(u.port));
        client.set_connection_timeout(connect_timeout_s, 0);
        client.set_read_timeout(read_timeout_s, 0);
        client.set_write_timeout(read_timeout_s, 0);
        client.set_keep_alive(false);
        // #1796: a redirect is followed only where the caller asks, and the one caller that
        // asks is the launcher's artefact fetch. A GitHub release asset -- the url
        // release.yml signs into every manifest -- answers 302 to a signed address on
        // another host; WinHTTP follows that by default, httplib does not, so a Pi read the
        // 302's empty body and refused the download as "HTTP 302" (measured,
        // testers/i1796_check.sh, before this line). Following it moves no trust: the
        // artefact is held to the signed manifest's size and SHA-256 wherever it came from
        // (ADR-0077 §6). Nothing else here follows one, so a Turnaus that answered the
        // score push or a manifest with a redirect is still read as the status it sent.
        client.set_follow_location(follow_redirects);
        httplib::Headers h;
        for (const auto &kv : headers)
        {
            h.emplace(kv.first, kv.second);
        }
        auto res = std::string(method) == "GET" ? client.Get((u.path_prefix + path).c_str(), h)
                                                : client.Post((u.path_prefix + path).c_str(), h, body, "application/json");
        if (!res)
        {
            r.transport_error = httplib::to_string(res.error());
            return r;
        }
        r.status = res->status;
        r.body = res->body;
        if (res->has_header("Retry-After"))
        {
            r.retry_after_s = atoi(res->get_header_value("Retry-After").c_str());
        }
        return r;
#endif
    }

    /** One POST of a JSON body. */
    inline Response postJson(const Url &u, const std::string &path, const std::string &body,
                             const std::map<std::string, std::string> &headers,
                             int connect_timeout_s, int read_timeout_s)
    {
        return perform(u, "POST", path, body, headers, connect_timeout_s, read_timeout_s);
    }

    /**
     * One GET. #1305 reads a signed manifest with it and sends no credential. #1796: the
     * launcher's artefact fetch passes follow_redirects, because a release asset is a
     * redirect (perform() says why that is safe); on Windows WinHTTP follows either way.
     */
    inline Response get(const Url &u, const std::string &path, int connect_timeout_s, int read_timeout_s,
                        bool follow_redirects = false)
    {
        return perform(u, "GET", path, std::string(), std::map<std::string, std::string>(), connect_timeout_s,
                       read_timeout_s, follow_redirects);
    }

    /**
     * turnaus#1912: one connection to Turnaus, kept open across requests where the
     * transport allows it, for ONE thread. perform() above opens a connection per request,
     * and on the Pi's Wi-Fi on 2026-10-20 the TLS handshake alone took 0.1..3.0 s -- paid
     * again on every dart.
     *
     * POSIX: an httplib::Client held between requests with keep-alive on. httplib 0.14.3
     * asks whether the kept socket is still alive before it reuses it (ClientImpl::send_,
     * detail::is_socket_alive) and opens a fresh one when the server has closed it, so an
     * idle connection the server timed out costs one handshake, which is what every request
     * cost before. On ANY error the kept client is thrown away, so the next request -- the
     * caller's retry -- is made on a fresh connection; nothing here retries by itself, so
     * nothing here can post one body twice. A server that answers HTTP/1.0 or says
     * `Connection: close` is honoured by httplib, which closes and reconnects next time.
     *
     * Windows: perform() exactly as before, so the WinHTTP path does not move.
     *
     * Not thread-safe by design: httplib serialises concurrent requests on one Client, so
     * two threads sharing a Session would be the single queue this exists to remove. Each
     * thread that posts owns its own.
     */
    class Session
    {
    public:
        Response perform(const Url &u, const char *method, const std::string &path, const std::string &body,
                         const std::map<std::string, std::string> &headers, int connect_timeout_s, int read_timeout_s)
        {
#ifdef _WIN32
            return odhttp::perform(u, method, path, body, headers, connect_timeout_s, read_timeout_s);
#else
            Response r;
            if (!u.valid)
            {
                r.transport_error = "malformed base url";
                return r;
            }
            if (u.tls && !tlsAvailable())
            {
                r.transport_error = "this build has no TLS transport";
                return r;
            }
            const std::string origin = (u.tls ? "https://" : "http://") + u.host + ":" + std::to_string(u.port);
            if (!client_ || origin_ != origin)
            {
                client_.reset(new httplib::Client(origin));
                origin_ = origin;
                client_->set_keep_alive(true);
                client_->set_follow_location(false);
                clients_built_++;
            }
            client_->set_connection_timeout(connect_timeout_s, 0);
            client_->set_read_timeout(read_timeout_s, 0);
            client_->set_write_timeout(read_timeout_s, 0);
            httplib::Headers h;
            for (const auto &kv : headers)
            {
                h.emplace(kv.first, kv.second);
            }
            auto res = std::string(method) == "GET" ? client_->Get((u.path_prefix + path).c_str(), h)
                                                    : client_->Post((u.path_prefix + path).c_str(), h, body,
                                                                    "application/json");
            if (!res)
            {
                r.transport_error = httplib::to_string(res.error());
                reset(); // the fallback: whatever comes next is asked on a fresh connection
                return r;
            }
            r.status = res->status;
            r.body = res->body;
            if (res->has_header("Retry-After"))
            {
                r.retry_after_s = atoi(res->get_header_value("Retry-After").c_str());
            }
            return r;
#endif
        }

        Response postJson(const Url &u, const std::string &path, const std::string &body,
                          const std::map<std::string, std::string> &headers, int connect_timeout_s, int read_timeout_s)
        {
            return perform(u, "POST", path, body, headers, connect_timeout_s, read_timeout_s);
        }

        /** Drop the kept connection; the next request opens a fresh one. */
        void reset()
        {
#ifndef _WIN32
            client_.reset();
            origin_.clear();
#endif
        }

        /** How many clients this session has built (POSIX); a census, never a decision. */
        int clientsBuilt() const { return clients_built_; }

    private:
#ifndef _WIN32
        std::unique_ptr<httplib::Client> client_;
        std::string origin_;
#endif
        int clients_built_ = 0;
    };
}
