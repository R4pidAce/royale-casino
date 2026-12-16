#include "api.hpp"

#include <algorithm>
#include <chrono>
#include <fstream>
#include <iterator>

#include "api_util.hpp"
#include "json.hpp"
#include "simulator.hpp"

namespace bj {

namespace {

Response json(int status, std::string body) { return jsonResponse(status, std::move(body)); }

Response error(int status, const std::string& message) { return errorResponse(status, message); }

const char* mimeFor(const std::string& path) {
    auto ends = [&](const char* ext) {
        std::string e = ext;
        return path.size() >= e.size() && path.compare(path.size() - e.size(), e.size(), e) == 0;
    };
    if (ends(".html")) return "text/html; charset=utf-8";
    if (ends(".css")) return "text/css; charset=utf-8";
    if (ends(".js")) return "text/javascript; charset=utf-8";
    if (ends(".json")) return "application/json; charset=utf-8";
    if (ends(".svg")) return "image/svg+xml";
    if (ends(".png")) return "image/png";
    if (ends(".ico")) return "image/x-icon";
    return "application/octet-stream";
}

}  // namespace

Api::Api(std::string webRoot, Rules rules, Money bankroll)
    : webRoot_(std::move(webRoot)), game_(rules, bankroll), roulette_(100000), poker_(3, 10000) {}

Response Api::handle(const Request& req) {
    // Only accept requests addressed to the loopback host (blocks DNS-rebinding attacks).
    auto host = req.headers.find("host");
    if (host != req.headers.end()) {
        const std::string& h = host->second;
        if (h.rfind("localhost", 0) != 0 && h.rfind("127.0.0.1", 0) != 0) return error(403, "Forbidden host");
    }
    if (req.path.rfind("/api/", 0) == 0) return handleApi(req);
    return serveStatic(req);
}

Response Api::handleApi(const Request& req) {
    const std::string& p = req.path;
    try {
        if (req.method == "GET" && p == "/api/state") return json(200, stateJson());
        if (req.method == "GET" && p == "/api/simulate") return json(200, simulateJson(req));
        if (req.method == "GET" && p == "/api/roulette/state") return json(200, rouletteJson());
        if (req.method == "GET" && p == "/api/poker/state") return json(200, pokerJson());
        if (req.method != "POST") return error(405, "Method not allowed");
        // A custom header forces a CORS preflight, so other websites cannot trigger actions.
        if (req.headers.find("x-requested-with") == req.headers.end()) return error(403, "Missing X-Requested-With header");

        if (p == "/api/roulette/spin") { rouletteSpin(req); return json(200, rouletteJson()); }
        if (p == "/api/roulette/reset") {
            roulette_.reset(std::clamp<long long>(intParam(req, "bankroll", 100000), 10000, 100000000));
            return json(200, rouletteJson());
        }
        if (p == "/api/poker/new") {
            poker_.reset(static_cast<int>(intParam(req, "bots", 3)), intParam(req, "stack", 10000));
            return json(200, pokerJson());
        }
        if (p == "/api/poker/deal") { poker_.deal(); return json(200, pokerJson()); }
        if (p == "/api/poker/step") { poker_.botStep(); return json(200, pokerJson()); }
        if (p == "/api/poker/action") { pokerAction(req); return json(200, pokerJson()); }

        if (p == "/api/bet") game_.placeBet(intParam(req, "amount", 0));
        else if (p == "/api/insurance") game_.takeInsurance(boolParam(req, "take", false));
        else if (p == "/api/hit") game_.hit();
        else if (p == "/api/stand") game_.stand();
        else if (p == "/api/double") game_.doubleDown();
        else if (p == "/api/split") game_.split();
        else if (p == "/api/surrender") game_.surrender();
        else if (p == "/api/next") game_.nextRound();
        else if (p == "/api/reset") game_.reset(rulesFromParams(req), intParam(req, "bankroll", 100000));
        else return error(404, "Unknown endpoint");
        return json(200, stateJson());
    } catch (const GameError& e) {
        return error(400, e.what());
    }
}

Rules Api::rulesFromParams(const Request& req) const {
    Rules r = game_.rules();
    r.decks = static_cast<int>(intParam(req, "decks", r.decks));
    r.dealerHitsSoft17 = boolParam(req, "h17", r.dealerHitsSoft17);
    r.doubleAfterSplit = boolParam(req, "das", r.doubleAfterSplit);
    r.surrender = boolParam(req, "surrender", r.surrender);
    r.insurance = boolParam(req, "insurance", r.insurance);
    auto bj = req.params.find("bjpays");
    if (bj != req.params.end()) r.blackjackPayout = bj->second == "6:5" ? 1.2 : 1.5;
    return r.sanitized();
}

std::string Api::simulateJson(const Request& req) const {
    long long rounds = std::clamp(intParam(req, "rounds", 100000), 1LL, 2'000'000LL);
    Rules r = rulesFromParams(req);
    auto t0 = std::chrono::steady_clock::now();
    SimResult s = simulate(r, rounds);
    double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();

    JsonWriter w;
    w.beginObject()
        .field("rounds", s.rounds)
        .field("handsWon", s.handsWon)
        .field("handsLost", s.handsLost)
        .field("handsPushed", s.handsPushed)
        .field("blackjacks", s.blackjacks)
        .field("wagered", s.wagered)
        .field("net", s.net)
        .field("returnToPlayer", s.returnToPlayer())
        .field("houseEdge", 1.0 - s.returnToPlayer())
        .field("millis", ms)
        .endObject();
    return w.str();
}

std::string Api::stateJson() const {
    const Game& g = game_;
    const Rules& r = g.rules();
    JsonWriter w;
    w.beginObject();
    w.field("phase", phaseName(g.phase()));
    w.field("round", g.round());
    w.field("bankroll", g.bankroll());
    w.field("lastBet", g.lastBet());
    w.field("message", g.message());
    w.field("roundNet", g.roundNet());

    w.key("rules").beginObject();
    w.field("decks", r.decks).field("h17", r.dealerHitsSoft17).field("bjPayout", r.blackjackPayout);
    w.field("das", r.doubleAfterSplit).field("surrender", r.surrender).field("insurance", r.insurance);
    w.field("maxHands", r.maxHands).field("minBet", r.minBet).field("maxBet", r.maxBet);
    w.field("penetration", r.penetration);
    w.endObject();

    const Hand& d = g.dealer();
    w.key("dealer").beginObject();
    w.key("cards").beginArray();
    for (std::size_t i = 0; i < d.cards.size(); ++i) {
        if (i == 1 && !g.holeRevealed()) w.beginObject().field("hidden", true).endObject();
        else writeCard(w, d.cards[i]);
    }
    w.endArray();
    w.field("revealed", g.holeRevealed());
    if (d.cards.empty()) {
        w.key("showing").null();
    } else {
        w.field("showing", d.cards[0].value());
    }
    if (g.holeRevealed()) {
        w.field("total", d.total()).field("soft", d.soft()).field("blackjack", d.blackjack()).field("bust", d.bust());
    } else {
        w.key("total").null();
    }
    w.endObject();

    w.key("hands").beginArray();
    for (const Hand& h : g.hands()) {
        w.beginObject();
        w.key("cards").beginArray();
        for (const Card& c : h.cards) writeCard(w, c);
        w.endArray();
        w.field("bet", h.bet).field("total", h.total()).field("soft", h.soft());
        w.field("done", h.done).field("doubled", h.doubled).field("bust", h.bust());
        w.field("blackjack", h.blackjack());
        w.field("outcome", outcomeName(h.outcome)).field("payout", h.payout);
        w.endObject();
    }
    w.endArray();
    w.field("active", g.phase() == Phase::PlayerTurn ? static_cast<long long>(g.activeIndex()) : -1LL);

    w.key("insurance").beginObject();
    w.field("offered", g.phase() == Phase::Insurance).field("affordable", g.canInsure());
    w.field("bet", g.insuranceBet()).field("payout", g.insurancePayout());
    w.endObject();

    w.key("actions").beginObject();
    w.field("bet", g.phase() == Phase::Betting && g.bankroll() >= r.minBet);
    w.field("hit", g.can(Action::Hit)).field("stand", g.can(Action::Stand));
    w.field("double", g.can(Action::Double)).field("split", g.can(Action::Split));
    w.field("surrender", g.can(Action::Surrender));
    w.field("next", g.phase() == Phase::Settled);
    w.endObject();

    w.key("hint");
    if (auto a = g.advice()) {
        w.beginObject().field("action", actionName(a->action)).field("reason", a->reason).endObject();
    } else {
        w.null();
    }

    w.key("shoe").beginObject();
    w.field("left", g.shoe().cardsLeft()).field("total", g.shoe().totalCards());
    w.field("decksLeft", g.shoe().decksLeft()).field("runningCount", g.runningCount());
    w.field("trueCount", g.trueCount()).field("shuffled", g.shuffledThisRound());
    w.endObject();

    const Stats& s = g.stats();
    w.key("stats").beginObject();
    w.field("rounds", s.rounds).field("handsWon", s.handsWon).field("handsLost", s.handsLost);
    w.field("handsPushed", s.handsPushed).field("blackjacks", s.blackjacks).field("surrenders", s.surrenders);
    w.field("wagered", s.wagered).field("net", s.net).field("biggestWin", s.biggestWin);
    w.field("peakBankroll", s.peakBankroll).field("winStreak", s.winStreak).field("bestWinStreak", s.bestWinStreak);
    w.endObject();

    w.endObject();
    return w.str();
}

Response Api::serveStatic(const Request& req) {
    if (req.method != "GET" && req.method != "HEAD") return {405, "text/plain; charset=utf-8", "Method not allowed"};

    std::string path = req.path == "/" ? "/index.html" : req.path;
    if (path.find("..") != std::string::npos || path.find('\\') != std::string::npos ||
        path.find(':') != std::string::npos || path.find('\0') != std::string::npos)
        return {403, "text/plain; charset=utf-8", "Forbidden"};

    std::ifstream file(webRoot_ + path, std::ios::binary);
    if (!file) return {404, "text/plain; charset=utf-8", "Not found"};
    std::string body((std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>());
    return {200, mimeFor(path), std::move(body)};
}

}  // namespace bj
