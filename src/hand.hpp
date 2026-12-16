#pragma once

#include <string>
#include <vector>

#include "card.hpp"
#include "rules.hpp"

namespace bj {

enum class Outcome { None, Blackjack, Win, Push, Lose, Bust, Surrender };

const char* outcomeName(Outcome o);

struct Hand {
    std::vector<Card> cards;
    Money bet = 0;
    bool fromSplit = false;
    bool splitAces = false;
    bool doubled = false;
    bool surrendered = false;
    bool done = false;
    Outcome outcome = Outcome::None;
    Money payout = 0;  // total returned to the bankroll when settled

    int total() const;
    bool soft() const;
    bool bust() const { return total() > 21; }
    // A natural: two cards totalling 21 on an unsplit hand.
    bool blackjack() const { return !fromSplit && cards.size() == 2 && total() == 21; }
};

}  // namespace bj
