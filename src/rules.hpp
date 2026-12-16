#pragma once

#include <algorithm>

namespace bj {

// All money is stored as integer cents to keep payouts (3:2, insurance, half-bet surrender) exact.
using Money = long long;

struct Rules {
    int decks = 6;
    double penetration = 0.75;      // fraction of the shoe dealt before reshuffling
    bool dealerHitsSoft17 = false;  // false = S17, true = H17
    double blackjackPayout = 1.5;   // 1.5 = 3:2, 1.2 = 6:5
    bool doubleAfterSplit = true;
    bool surrender = true;          // late surrender
    bool insurance = true;
    int maxHands = 4;               // maximum hands after splitting
    Money minBet = 500;
    Money maxBet = 50000;

    Rules sanitized() const {
        Rules r = *this;
        r.decks = std::clamp(r.decks, 1, 8);
        r.penetration = std::clamp(r.penetration, 0.5, 0.9);
        r.maxHands = std::clamp(r.maxHands, 2, 4);
        r.minBet = std::max<Money>(r.minBet, 100);
        r.maxBet = std::max(r.maxBet, r.minBet);
        if (r.blackjackPayout != 1.2) r.blackjackPayout = 1.5;
        return r;
    }
};

}  // namespace bj
