#pragma once

#include <cctype>
#include <map>
#include <string>

namespace bj {

struct Request {
    std::string method;
    std::string path;                                 // decoded, without query string
    std::map<std::string, std::string> params;        // decoded query parameters
    std::map<std::string, std::string> headers;       // header names lowercased
    std::string body;
};

struct Response {
    int status = 200;
    std::string contentType = "application/json";
    std::string body;
};

inline std::string urlDecode(const std::string& s) {
    std::string out;
    out.reserve(s.size());
    for (std::size_t i = 0; i < s.size(); ++i) {
        if (s[i] == '+') {
            out += ' ';
        } else if (s[i] == '%' && i + 2 < s.size() && std::isxdigit(static_cast<unsigned char>(s[i + 1])) &&
                   std::isxdigit(static_cast<unsigned char>(s[i + 2]))) {
            out += static_cast<char>(std::stoi(s.substr(i + 1, 2), nullptr, 16));
            i += 2;
        } else {
            out += s[i];
        }
    }
    return out;
}

inline void parseQuery(const std::string& q, std::map<std::string, std::string>& out) {
    std::size_t i = 0;
    while (i <= q.size()) {
        std::size_t amp = q.find('&', i);
        if (amp == std::string::npos) amp = q.size();
        std::string pair = q.substr(i, amp - i);
        if (!pair.empty()) {
            std::size_t eq = pair.find('=');
            if (eq == std::string::npos) out[urlDecode(pair)] = "";
            else out[urlDecode(pair.substr(0, eq))] = urlDecode(pair.substr(eq + 1));
        }
        i = amp + 1;
    }
}

}  // namespace bj
