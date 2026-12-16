#pragma once

#include <cstdint>
#include <functional>
#include <mutex>
#include <string>

#include "request.hpp"

namespace bj {

// Small blocking HTTP/1.1 server bound to the loopback interface.
// Each connection is served on its own thread; handler calls are serialized.
class HttpServer {
public:
    using Handler = std::function<Response(const Request&)>;

    HttpServer(int port, Handler handler);
    ~HttpServer();

    // Binds the loopback port. Returns false (with a message) if that fails.
    bool listen(std::string& error);
    // Serves requests until stop() is called. Requires a successful listen().
    void serve();
    // listen() followed by serve().
    bool run(std::string& error);
    void stop();
    int port() const { return port_; }

private:
    int port_;
    Handler handler_;
    std::mutex handlerMutex_;
    std::intptr_t listenSocket_ = -1;
    bool stopping_ = false;
    void serveClient(std::intptr_t client);
};

}  // namespace bj
