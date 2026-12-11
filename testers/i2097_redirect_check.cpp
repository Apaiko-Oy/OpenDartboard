// turnaus#2097: the launcher's artefact fetch follows GitHub's redirect to the asset host
// and the asset host is asked as ITSELF, with the signed query exactly as it was handed
// out. Read testers/i2097_check.sh first.
//
// WHAT IS REAL: the launcher's own fetchArtefactOverHttp() -- the function a board calls --
// and odhttp's POSIX transport under it, pointed by OD_UPDATE_ARTEFACT_BASE at
// testers/i2097_server.py. Every fact about what was SENT is read out of that server's
// access log, never out of the launcher.
//
//   i2097_redirect_check <redirector port> <asset authority> <good bytes> <access log>
//
// Exit 0 only when every line is ok.

#include "launcher/apply_update.hpp"

#include <cstdlib>
#include <fstream>
#include <iostream>
#include <sstream>
#include <string>
#include <vector>

static int failures = 0;
static void note(bool ok, const std::string &what)
{
    std::cout << (ok ? "ok   " : "FAIL ") << what << std::endl;
    if (!ok)
    {
        failures++;
    }
}

static std::string slurp(const std::string &path)
{
    std::ifstream in(path.c_str(), std::ios::binary);
    std::stringstream s;
    s << in.rdbuf();
    return s.str();
}

int main(int argc, char **argv)
{
    if (argc != 5)
    {
        std::cerr << "usage: i2097_redirect_check <redirector port> <asset authority> <good> <log>" << std::endl;
        return 2;
    }
    const std::string port = argv[1], asset = argv[2], good = slurp(argv[3]), log = argv[4];
    const std::string base = "http://127.0.0.1:" + port;
    setenv("OD_UPDATE_ARTEFACT_BASE", base.c_str(), 1);

    // The url release.yml signs into a manifest, as the board's manifest names it.
    const std::string url =
        "https://github.com/Apaiko-Oy/OpenDartboard/releases/download/v0.1.22/opendartboard-0.1.22-linux-arm64.tar.gz";
    odhttp::Response r = launcher::fetchArtefactOverHttp(url);
    std::cout << "     | status=" << r.status << " bytes=" << r.body.size() << " transport_error='"
              << r.transport_error << "'" << std::endl;

    std::vector<std::string> lines;
    {
        std::istringstream in(slurp(log));
        std::string line;
        while (std::getline(in, line))
        {
            lines.push_back(line);
            std::cout << "     | log: " << line << std::endl;
        }
    }

    note(r.status == 200, "the fetch through the redirect answers 200 (the club board read 403)");
    note(r.body == good, "the bytes are the asset host's, whole (" + std::to_string(good.size()) + ")");
    note(lines.size() == 2, "two requests: one at the redirector, one at the asset host");
    if (lines.size() >= 1)
    {
        note(lines[0].rfind("redirector 302 host=127.0.0.1:" + port + " /Apaiko-Oy/OpenDartboard/releases/", 0) == 0,
             "the first request is the manifest's path at the redirector");
    }
    if (lines.size() >= 2)
    {
        note(lines[1].rfind("assets ", 0) == 0, "the second request reaches the asset host");
        note(lines[1].find(" host=" + asset + " ") != std::string::npos,
             "the asset host is asked with Host: " + asset + " -- not the redirector's name carried over");
        note(lines[1].find("rscd=attachment%3B") != std::string::npos &&
                 lines[1].find("sig=Zm9vYmFy") != std::string::npos,
             "the signed query reaches the asset host");
        // #2097, the cause: httplib's own redirect wrote rscd's `+` as %2B, and Azure, asked
        // on a cold cache, refuses that as a signature that does not match.
        note(lines[1].find("rscd=attachment%3B+filename%3D") != std::string::npos,
             "rscd's `+` reaches the asset host as `+`, not re-encoded as %2B (Azure refuses %2B)");
        note(lines[1].rfind("assets 200 ", 0) == 0, "the asset host accepts the request");
    }
    std::cout << (failures == 0 ? "I2097 PASS" : "I2097 FAIL") << std::endl;
    return failures == 0 ? 0 : 1;
}
