#include "http_server.hpp"

#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <thread>

#ifdef _WIN32
#include <winsock2.h>
#include <ws2tcpip.h>
using socket_t = SOCKET;
static const socket_t kInvalid = INVALID_SOCKET;
static void closeSocket(socket_t s) { closesocket(s); }
#else
#include <arpa/inet.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <sys/time.h>
#include <unistd.h>
using socket_t = int;
static const socket_t kInvalid = -1;
static void closeSocket(socket_t s) { close(s); }
#endif

namespace bj {

namespace {

constexpr std::size_t kMaxHeader = 16 * 1024;
constexpr std::size_t kMaxBody = 64 * 1024;

const char* reason(int status) {
    switch (status) {
        case 200: return "OK";
        case 400: return "Bad Request";
        case 403: return "Forbidden";
        case 404: return "Not Found";
        case 405: return "Method Not Allowed";
        default: return "Internal Server Error";
    }
}

void setTimeout(socket_t s, int ms) {
#ifdef _WIN32
    DWORD v = static_cast<DWORD>(ms);
    setsockopt(s, SOL_SOCKET, SO_RCVTIMEO, reinterpret_cast<const char*>(&v), sizeof v);
    setsockopt(s, SOL_SOCKET, SO_SNDTIMEO, reinterpret_cast<const char*>(&v), sizeof v);
#else
    timeval tv{ms / 1000, (ms % 1000) * 1000};
    setsockopt(s, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof tv);
    setsockopt(s, SOL_SOCKET, SO_SNDTIMEO, &tv, sizeof tv);
#endif
}

void sendAll(socket_t s, const std::string& data) {
    std::size_t sent = 0;
    while (sent < data.size()) {
        int n = static_cast<int>(send(s, data.data() + sent, static_cast<int>(data.size() - sent), 0));
        if (n <= 0) return;
        sent += static_cast<std::size_t>(n);
    }
}

std::string lower(std::string s) {
    std::transform(s.begin(), s.end(), s.begin(), [](unsigned char c) { return std::tolower(c); });
    return s;
}

std::string trim(const std::string& s) {
    std::size_t b = s.find_first_not_of(" \t"), e = s.find_last_not_of(" \t\r");
    return b == std::string::npos ? "" : s.substr(b, e - b + 1);
}

// Reads and parses one request. Returns the HTTP status to reject with, or 0 on success.
int readRequest(socket_t s, Request& req) {
    std::string raw;
    char buf[4096];
    std::size_t headerEnd = std::string::npos;
    while (headerEnd == std::string::npos) {
        int n = static_cast<int>(recv(s, buf, sizeof buf, 0));
        if (n <= 0) return 400;
        raw.append(buf, static_cast<std::size_t>(n));
        headerEnd = raw.find("\r\n\r\n");
        if (headerEnd == std::string::npos && raw.size() > kMaxHeader) return 400;
    }

    std::string head = raw.substr(0, headerEnd);
    std::size_t lineEnd = head.find("\r\n");
    std::string requestLine = head.substr(0, lineEnd);
    std::size_t sp1 = requestLine.find(' '), sp2 = requestLine.rfind(' ');
    if (sp1 == std::string::npos || sp2 == sp1) return 400;
    req.method = requestLine.substr(0, sp1);
    std::string target = requestLine.substr(sp1 + 1, sp2 - sp1 - 1);

    std::size_t q = target.find('?');
    req.path = urlDecode(target.substr(0, q));
    if (q != std::string::npos) parseQuery(target.substr(q + 1), req.params);

    std::size_t pos = lineEnd;
    while (pos != std::string::npos && pos < head.size()) {
        pos += 2;
        std::size_t next = head.find("\r\n", pos);
        std::string line = head.substr(pos, next == std::string::npos ? std::string::npos : next - pos);
        std::size_t colon = line.find(':');
        if (colon != std::string::npos) req.headers[lower(line.substr(0, colon))] = trim(line.substr(colon + 1));
        pos = next;
    }

    std::size_t contentLength = 0;
    auto it = req.headers.find("content-length");
    if (it != req.headers.end()) contentLength = static_cast<std::size_t>(std::strtoull(it->second.c_str(), nullptr, 10));
    if (contentLength > kMaxBody) return 400;

    req.body = raw.substr(headerEnd + 4);
    while (req.body.size() < contentLength) {
        int n = static_cast<int>(recv(s, buf, sizeof buf, 0));
        if (n <= 0) return 400;
        req.body.append(buf, static_cast<std::size_t>(n));
    }
    return 0;
}

}  // namespace

HttpServer::HttpServer(int port, Handler handler) : port_(port), handler_(std::move(handler)) {}

HttpServer::~HttpServer() { stop(); }

bool HttpServer::listen(std::string& error) {
#ifdef _WIN32
    WSADATA wsa;
    if (WSAStartup(MAKEWORD(2, 2), &wsa) != 0) {
        error = "WSAStartup failed";
        return false;
    }
#endif
    socket_t ls = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    if (ls == kInvalid) {
        error = "Could not create socket";
        return false;
    }
#ifndef _WIN32
    int yes = 1;
    setsockopt(ls, SOL_SOCKET, SO_REUSEADDR, &yes, sizeof yes);
#endif
    sockaddr_in addr{};
    addr.sin_family = AF_INET;
    addr.sin_port = htons(static_cast<unsigned short>(port_));
    inet_pton(AF_INET, "127.0.0.1", &addr.sin_addr);  // loopback only
    if (bind(ls, reinterpret_cast<sockaddr*>(&addr), sizeof addr) != 0 || ::listen(ls, 16) != 0) {
        error = "Could not listen on port " + std::to_string(port_) + " (is it already in use?)";
        closeSocket(ls);
        return false;
    }
    listenSocket_ = static_cast<std::intptr_t>(ls);
    return true;
}

bool HttpServer::run(std::string& error) {
    if (!listen(error)) return false;
    serve();
    return true;
}

void HttpServer::serve() {
    socket_t ls = static_cast<socket_t>(listenSocket_);
    while (!stopping_) {
        socket_t client = accept(ls, nullptr, nullptr);
        if (client == kInvalid) {
            if (stopping_) break;
            continue;
        }
        std::thread(&HttpServer::serveClient, this, static_cast<std::intptr_t>(client)).detach();
    }
}

void HttpServer::stop() {
    if (listenSocket_ == -1) return;
    stopping_ = true;
    closeSocket(static_cast<socket_t>(listenSocket_));
    listenSocket_ = -1;
}

void HttpServer::serveClient(std::intptr_t clientHandle) {
    socket_t client = static_cast<socket_t>(clientHandle);
    setTimeout(client, 5000);

    Request req;
    Response res;
    int err = readRequest(client, req);
    if (err != 0) {
        res = {err, "text/plain; charset=utf-8", "Bad request"};
    } else {
        std::lock_guard<std::mutex> lock(handlerMutex_);
        try {
            res = handler_(req);
        } catch (const std::exception& e) {
            res = {500, "text/plain; charset=utf-8", e.what()};
        }
    }

    std::string out = "HTTP/1.1 " + std::to_string(res.status) + " " + reason(res.status) + "\r\n";
    out += "Content-Type: " + res.contentType + "\r\n";
    out += "Content-Length: " + std::to_string(res.body.size()) + "\r\n";
    out += "Cache-Control: no-store\r\nX-Content-Type-Options: nosniff\r\nConnection: close\r\n\r\n";
    if (req.method != "HEAD") out += res.body;
    sendAll(client, out);
    closeSocket(client);
}

}  // namespace bj
