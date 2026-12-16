#include "strategy.hpp"

namespace bj {

const char* actionName(Action a) {
    switch (a) {
        case Action::Hit: return "hit";
        case Action::Stand: return "stand";
        case Action::Double: return "double";
        case Action::Split: return "split";
        case Action::Surrender: return "surrender";
    }
    return "";
}

namespace {

std::string upName(const Card& up) { return up.isAce() ? "Ace" : std::to_string(up.value()); }

std::string describe(const Hand& h, const Card& up, bool pair) {
    std::string d;
    if (pair) d = "Pair of " + (h.cards[0].isAce() ? std::string("Aces") : std::to_string(h.cards[0].value()) + "s");
    else d = std::string(h.soft() ? "Soft " : "Hard ") + std::to_string(h.total());
    return d + " vs " + upName(up);
}

bool between(int v, int lo, int hi) { return v >= lo && v <= hi; }

}  // namespace

Advice advise(const Hand& hand, const Card& up, const Options& opts, const Rules& rules) {
    const int u = up.value();  // 2-11 (11 = Ace)
    const int total = hand.total();
    const bool soft = hand.soft();
    const bool h17 = rules.dealerHitsSoft17;
    const bool dbl = opts.canDouble;

    auto make = [&](Action a, bool pair = false) { return Advice{a, describe(hand, up, pair)}; };

    // Late surrender
    if (opts.canSurrender && !soft) {
        const bool eights = hand.cards.size() == 2 && hand.cards[0].rank == 8 && hand.cards[1].rank == 8;
        if (total == 16 && !eights && (u == 9 || u == 10 || u == 11)) return make(Action::Surrender);
        if (total == 15 && u == 10) return make(Action::Surrender);
        if (h17 && u == 11 && (total == 15 || total == 17)) return make(Action::Surrender);
    }

    // Pairs
    if (opts.canSplit && hand.cards.size() == 2) {
        const bool das = rules.doubleAfterSplit;
        bool split = false;
        switch (hand.cards[0].value()) {
            case 11:
            case 8: split = true; break;
            case 9: split = between(u, 2, 6) || u == 8 || u == 9; break;
            case 7: split = u <= 7; break;
            case 6: split = das ? u <= 6 : between(u, 3, 6); break;
            case 4: split = das && (u == 5 || u == 6); break;
            case 3:
            case 2: split = das ? u <= 7 : between(u, 4, 7); break;
            default: break;
        }
        if (split) return make(Action::Split, true);
    }

    const bool pairHand = hand.cards.size() == 2 && hand.cards[0].value() == hand.cards[1].value();
    auto result = [&](Action a) { return Advice{a, describe(hand, up, pairHand && opts.canSplit)}; };

    if (soft) {
        if (total >= 20) return result(Action::Stand);
        if (total == 19) return result(h17 && u == 6 && dbl ? Action::Double : Action::Stand);
        if (total == 18) {
            if (dbl && (between(u, 3, 6) || (h17 && u == 2))) return result(Action::Double);
            return result(u <= 8 ? Action::Stand : Action::Hit);
        }
        if (total == 17) return result(dbl && between(u, 3, 6) ? Action::Double : Action::Hit);
        if (total == 15 || total == 16) return result(dbl && between(u, 4, 6) ? Action::Double : Action::Hit);
        return result(dbl && between(u, 5, 6) ? Action::Double : Action::Hit);
    }

    if (total >= 17) return result(Action::Stand);
    if (total >= 13) return result(u <= 6 ? Action::Stand : Action::Hit);
    if (total == 12) return result(between(u, 4, 6) ? Action::Stand : Action::Hit);
    if (total == 11) return result(dbl && (u != 11 || h17) ? Action::Double : Action::Hit);
    if (total == 10) return result(dbl && u <= 9 ? Action::Double : Action::Hit);
    if (total == 9) return result(dbl && between(u, 3, 6) ? Action::Double : Action::Hit);
    return result(Action::Hit);
}

}  // namespace bj
