#include "roulette.hpp"

#include <algorithm>
#include <set>

namespace bj {

namespace {

const std::array<int, 37> kWheel = {0,  32, 15, 19, 4,  21, 2,  25, 17, 34, 6,  27, 13, 36, 11, 30, 8,  23,
                                    10, 5,  24, 16, 33, 1,  20, 14, 31, 9,  22, 18, 29, 7,  28, 12, 35, 3,
                                    26};

const std::set<int> kReds = {1, 3, 5, 7, 9, 12, 14, 16, 18, 19, 21, 23, 25, 27, 30, 32, 34, 36};

// Every wager that exists on a real table, as sorted number lists.
std::set<std::vector<int>> buildLegalBets() {
    std::set<std::vector<int>> legal;
    auto add = [&](std::vector<int> v) {
        std::sort(v.begin(), v.end());
        legal.insert(std::move(v));
    };

    for (int n = 0; n <= 36; ++n) add({n});                                   // straight up
    for (int n = 1; n <= 33; ++n) add({n, n + 3});                            // split across
    for (int n = 1; n <= 35; ++n)
        if (n % 3 != 0) add({n, n + 1});                                      // split down
    add({0, 1});
    add({0, 2});
    add({0, 3});
    add({0, 1, 2});                                                           // trio
    add({0, 2, 3});
    add({0, 1, 2, 3});                                                        // first four
    for (int k = 0; k < 12; ++k) add({3 * k + 1, 3 * k + 2, 3 * k + 3});      // street
    for (int n = 1; n <= 32; ++n)
        if (n % 3 != 0) add({n, n + 1, n + 3, n + 4});                        // corner
    for (int k = 0; k < 11; ++k)
        add({3 * k + 1, 3 * k + 2, 3 * k + 3, 3 * k + 4, 3 * k + 5, 3 * k + 6});  // six line

    for (int c = 1; c <= 3; ++c) {                                            // columns
        std::vector<int> v;
        for (int n = c; n <= 36; n += 3) v.push_back(n);
        add(v);
    }
    for (int d = 0; d < 3; ++d) {                                             // dozens
        std::vector<int> v;
        for (int n = 1; n <= 12; ++n) v.push_back(d * 12 + n);
        add(v);
    }
    std::vector<int> red, black, even, odd, low, high;                        // even-money
    for (int n = 1; n <= 36; ++n) {
        (kReds.count(n) ? red : black).push_back(n);
        (n % 2 == 0 ? even : odd).push_back(n);
        (n <= 18 ? low : high).push_back(n);
    }
    for (auto* v : {&red, &black, &even, &odd, &low, &high}) add(*v);
    return legal;
}

const std::set<std::vector<int>>& legalBets() {
    static const std::set<std::vector<int>> legal = buildLegalBets();
    return legal;
}

std::uint64_t makeSeed(std::uint64_t seed) {
    if (seed != 0) return seed;
    std::random_device rd;
    return (static_cast<std::uint64_t>(rd()) << 32) ^ rd();
}

}  // namespace

Roulette::Roulette(Money bankroll, std::uint64_t seed) : rng_(makeSeed(seed)), bankroll_(bankroll) {}

void Roulette::reset(Money bankroll) {
    bankroll_ = bankroll;
    last_ = RouletteSpin{};
    history_.clear();
    counts_.fill(0);
    stats_ = RouletteStats{};
}

bool Roulette::isRed(int number) { return kReds.count(number) != 0; }

bool Roulette::isValidBet(std::vector<int> numbers) {
    std::sort(numbers.begin(), numbers.end());
    return legalBets().count(numbers) != 0;
}

const std::array<int, 37>& Roulette::wheelOrder() { return kWheel; }

const RouletteSpin& Roulette::spin(std::vector<RouletteBet> bets, int forcedNumber) {
    if (bets.empty()) throw GameError("Place at least one bet");
    if (bets.size() > kMaxSpots) throw GameError("Too many bets on the table");

    Money total = 0;
    for (RouletteBet& b : bets) {
        std::sort(b.numbers.begin(), b.numbers.end());
        if (!isValidBet(b.numbers)) throw GameError("That is not a valid roulette bet");
        if (b.amount < kMinBet) throw GameError("Minimum bet is $1");
        if (b.amount > kMaxBet) throw GameError("Maximum bet per spot is $1,000");
        total += b.amount;
    }
    if (total > bankroll_) throw GameError("Not enough chips");

    bankroll_ -= total;
    int number = forcedNumber;
    if (number < 0 || number > 36) number = std::uniform_int_distribution<int>(0, 36)(rng_);

    RouletteSpin result;
    result.id = stats_.spins + 1;
    result.number = number;
    result.staked = total;
    for (const RouletteBet& b : bets) {
        RouletteBetResult r;
        r.numbers = b.numbers;
        r.amount = b.amount;
        r.won = std::binary_search(b.numbers.begin(), b.numbers.end(), number);
        // 36 / covered numbers is whole for every legal bet: straight pays 35:1, red/black 1:1, ...
        if (r.won) r.returned = b.amount * (36 / static_cast<Money>(b.numbers.size()));
        result.returned += r.returned;
        result.bets.push_back(std::move(r));
    }
    bankroll_ += result.returned;

    ++stats_.spins;
    stats_.wagered += total;
    stats_.net += result.net();
    stats_.biggestWin = std::max(stats_.biggestWin, result.net());
    if (number == 0) ++stats_.greens;
    else if (isRed(number)) ++stats_.reds;
    else ++stats_.blacks;
    ++counts_[static_cast<std::size_t>(number)];
    history_.push_back(number);
    if (history_.size() > 40) history_.erase(history_.begin());

    last_ = std::move(result);
    return last_;
}

}  // namespace bj
