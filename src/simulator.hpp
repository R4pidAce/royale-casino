#pragma once

#include <cstdint>

#include "game.hpp"

namespace bj {

struct SimResult {
    long long rounds = 0;
    long long handsWon = 0;
    long long handsLost = 0;
    long long handsPushed = 0;
    long long blackjacks = 0;
    Money wagered = 0;
    Money net = 0;
    // Expected player return per unit wagered (1.0 = break-even).
    double returnToPlayer() const { return wagered ? 1.0 + static_cast<double>(net) / wagered : 0.0; }
};

// Plays `rounds` flat-bet rounds using perfect basic strategy (no insurance).
SimResult simulate(const Rules& rules, long long rounds, std::uint64_t seed = 0);

}  // namespace bj
