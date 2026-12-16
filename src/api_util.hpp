#pragma once

#include <string>

#include "card.hpp"
#include "errors.hpp"
#include "http_server.hpp"
#include "json.hpp"

namespace bj {

inline Response jsonResponse(int status, std::string body) {
    return {status, "application/json; charset=utf-8", std::move(body)};
}

inline Response errorResponse(int status, const std::string& message) {
    JsonWriter w;
    w.beginObject().field("error", message).endObject();
    return jsonResponse(status, w.str());
}

inline long long intParam(const Request& req, const std::string& key, long long fallback) {
    auto it = req.params.find(key);
    if (it == req.params.end() || it->second.empty()) return fallback;
    try {
        return std::stoll(it->second);
    } catch (...) {
        throw GameError("Invalid value for '" + key + "'");
    }
}

inline bool boolParam(const Request& req, const std::string& key, bool fallback) {
    auto it = req.params.find(key);
    if (it == req.params.end()) return fallback;
    return it->second == "1" || it->second == "true";
}

inline std::string stringParam(const Request& req, const std::string& key) {
    auto it = req.params.find(key);
    return it == req.params.end() ? std::string() : it->second;
}

inline void writeCard(JsonWriter& w, const Card& c) {
    w.beginObject().field("r", c.rankName()).field("s", std::string(1, c.suitChar())).endObject();
}

}  // namespace bj
