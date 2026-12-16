// WebAssembly entry point: lets the browser call the same Api class the native server uses.
// Built with Emscripten, see scripts/build-web.ps1.
#include <exception>
#include <string>

#include "api.hpp"
#include "json.hpp"
#include "request.hpp"

namespace {

bj::Api& api() {
    static bj::Api instance("");  // no static files: the web server hosts those
    return instance;
}

std::string lastBody;
int lastStatus = 200;

}  // namespace

extern "C" {

// method: "GET" or "POST". path: for example "/api/roulette/spin". query: URL-encoded, without '?'.
const char* bj_request(const char* method, const char* path, const char* query) {
    bj::Request req;
    req.method = method ? method : "GET";
    req.path = path ? path : "/";
    bj::parseQuery(query ? query : "", req.params);
    req.headers["x-requested-with"] = "wasm";  // same-origin by construction, so the CSRF guard is satisfied

    try {
        bj::Response res = api().handle(req);
        lastStatus = res.status;
        lastBody = std::move(res.body);
    } catch (const std::exception& e) {
        bj::JsonWriter w;
        w.beginObject().field("error", std::string(e.what())).endObject();
        lastStatus = 500;
        lastBody = w.str();
    }
    return lastBody.c_str();
}

int bj_status() { return lastStatus; }

}
