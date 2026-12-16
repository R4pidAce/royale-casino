#pragma once

#include <array>
#include <cstdint>
#include <random>
#include <vector>

#include "errors.hpp"
#include "rules.hpp"

namespace bj {

// A wager on a set of numbers (straight, split, street, corner, line, column, dozen, ...).
struct RouletteBet {
    std::vector<int> numbers;
    Money amount = 0;
};

struct RouletteBetResult {
    std::vector<int> numbers;
    Money amount = 0;
    bool won = false;
    Money returned = 0;  // stake plus winnings, 0 when the bet lost
};

struct RouletteSpin {
    long long id = 0;
    int number = -1;
    std::vector<RouletteBetResult> bets;
    Money staked = 0;
    Money returned = 0;
    Money net() const { return returned - staked; }
};

struct RouletteStats {
    long long spins = 0;
    Money wagered = 0;
    Money net = 0;
    Money biggestWin = 0;
    int reds = 0, blacks = 0, greens = 0;
};

// European single-zero roulette. Bets are validated against the real table layout, so a
// client cannot invent a bet (such as a "split" of two distant numbers) with better odds.
class Roulette {
public:
    static constexpr Money kMinBet = 100;
    static constexpr Money kMaxBet = 100000;
    static constexpr std::size_t kMaxSpots = 80;

    explicit Roulette(Money bankroll = 100000, std::uint64_t seed = 0);

    void reset(Money bankroll);
    // Places all bets, spins and pays out. `forcedNumber` (0-36) is for tests.
    const RouletteSpin& spin(std::vector<RouletteBet> bets, int forcedNumber = -1);

    Money bankroll() const { return bankroll_; }
    const RouletteSpin& last() const { return last_; }
    const std::vector<int>& history() const { return history_; }
    const std::array<int, 37>& counts() const { return counts_; }
    const RouletteStats& stats() const { return stats_; }

    static bool isRed(int number);
    static bool isValidBet(std::vector<int> numbers);
    static const std::array<int, 37>& wheelOrder();

private:
    std::mt19937_64 rng_;
    Money bankroll_;
    RouletteSpin last_;
    std::vector<int> history_;
    std::array<int, 37> counts_{};
    RouletteStats stats_;
};

}  // namespace bj
