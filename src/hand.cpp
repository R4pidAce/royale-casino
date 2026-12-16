#include "hand.hpp"

namespace bj {

const char* outcomeName(Outcome o) {
    switch (o) {
        case Outcome::Blackjack: return "blackjack";
        case Outcome::Win: return "win";
        case Outcome::Push: return "push";
        case Outcome::Lose: return "lose";
        case Outcome::Bust: return "bust";
        case Outcome::Surrender: return "surrender";
        default: return "";
    }
}

namespace {
// Returns the best total and how many aces are still counted as 11.
struct Eval {
    int total;
    int softAces;
};

Eval evaluate(const std::vector<Card>& cards) {
    int total = 0, aces = 0;
    for (const Card& c : cards) {
        total += c.value();
        if (c.isAce()) ++aces;
    }
    while (total > 21 && aces > 0) {
        total -= 10;
        --aces;
    }
    return {total, aces};
}
}  // namespace

int Hand::total() const { return evaluate(cards).total; }

bool Hand::soft() const { return evaluate(cards).softAces > 0; }

}  // namespace bj
