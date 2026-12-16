#pragma once

#include <string>

#include "game.hpp"
#include "http_server.hpp"
#include "poker.hpp"
#include "roulette.hpp"

namespace bj {

// Maps HTTP requests onto the game engines and serves the static web client.
class Api {
public:
    Api(std::string webRoot, Rules rules = {}, Money bankroll = 100000);

    Response handle(const Request& req);

private:
    Response handleApi(const Request& req);
    Response serveStatic(const Request& req);
    Rules rulesFromParams(const Request& req) const;

    // Blackjack (api.cpp)
    std::string stateJson() const;
    std::string simulateJson(const Request& req) const;

    // Roulette and poker (api_games.cpp)
    std::string rouletteJson() const;
    void rouletteSpin(const Request& req);
    std::string pokerJson() const;
    void pokerAction(const Request& req);

    std::string webRoot_;
    Game game_;
    Roulette roulette_;
    Poker poker_;
};

}  // namespace bj
