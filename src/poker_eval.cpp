#include "poker_eval.hpp"

#include <algorithm>
#include <functional>

namespace bj {

namespace {

int rankValue(const Card& c) { return c.rank == 1 ? 14 : c.rank; }

struct Group {
    int count;
    int rank;
};

}  // namespace

HandScore evaluate5(const Card* cards) {
    int ranks[5];
    bool flush = true;
    for (int i = 0; i < 5; ++i) {
        ranks[i] = rankValue(cards[i]);
        if (cards[i].suit != cards[0].suit) flush = false;
    }
    std::sort(ranks, ranks + 5, std::greater<int>());

    int counts[15] = {};
    for (int r : ranks) ++counts[r];
    Group groups[5];
    int groupCount = 0;
    for (int r = 14; r >= 2; --r)
        if (counts[r]) groups[groupCount++] = {counts[r], r};
    // Insertion sort: bigger groups first, then higher rank (at most five elements).
    for (int i = 1; i < groupCount; ++i) {
        const Group g = groups[i];
        int j = i - 1;
        while (j >= 0 && (groups[j].count < g.count || (groups[j].count == g.count && groups[j].rank < g.rank))) {
            groups[j + 1] = groups[j];
            --j;
        }
        groups[j + 1] = g;
    }

    bool straight = false;
    int high = ranks[0];
    if (groupCount == 5) {
        if (ranks[0] - ranks[4] == 4) {
            straight = true;
        } else if (ranks[0] == 14 && ranks[1] == 5 && ranks[4] == 2) {  // A-2-3-4-5, the wheel
            straight = true;
            high = 5;
        }
    }

    int category;
    if (straight && flush) category = 8;
    else if (groups[0].count == 4) category = 7;
    else if (groups[0].count == 3 && groups[1].count == 2) category = 6;
    else if (flush) category = 5;
    else if (straight) category = 4;
    else if (groups[0].count == 3) category = 3;
    else if (groups[0].count == 2 && groups[1].count == 2) category = 2;
    else if (groups[0].count == 2) category = 1;
    else category = 0;

    int order[5] = {0, 0, 0, 0, 0};
    if (straight) {
        order[0] = high;
    } else {
        int k = 0;
        for (int g = 0; g < groupCount; ++g)
            for (int n = 0; n < groups[g].count; ++n) order[k++] = groups[g].rank;
    }

    HandScore score = static_cast<HandScore>(category) << 20;
    for (int i = 0; i < 5; ++i) score |= static_cast<HandScore>(order[i]) << (16 - 4 * i);
    return score;
}

HandScore bestOf(const std::vector<Card>& cards) {
    const int n = static_cast<int>(cards.size());
    HandScore best = 0;
    for (int mask = 0; mask < (1 << n); ++mask) {
        if (__builtin_popcount(static_cast<unsigned>(mask)) != 5) continue;
        Card pick[5];
        int k = 0;
        for (int i = 0; i < n; ++i)
            if (mask & (1 << i)) pick[k++] = cards[static_cast<std::size_t>(i)];
        best = std::max(best, evaluate5(pick));
    }
    return best;
}

int handCategory(HandScore score) { return static_cast<int>(score >> 20); }

std::string handName(HandScore score) {
    static const char* names[] = {"High Card",   "Pair",       "Two Pair",       "Three of a Kind", "Straight",
                                  "Flush",       "Full House", "Four of a Kind", "Straight Flush"};
    const int category = handCategory(score);
    if (category == 8 && ((score >> 16) & 0xF) == 14) return "Royal Flush";
    return names[category];
}

double estimateEquity(const Card* hole, const std::vector<Card>& board, int opponents, int sims,
                      std::mt19937_64& rng) {
    if (opponents <= 0) return 1.0;

    std::vector<Card> deck;
    deck.reserve(52);
    auto known = [&](const Card& c) {
        if ((c.rank == hole[0].rank && c.suit == hole[0].suit) || (c.rank == hole[1].rank && c.suit == hole[1].suit))
            return true;
        return std::any_of(board.begin(), board.end(),
                           [&](const Card& b) { return b.rank == c.rank && b.suit == c.suit; });
    };
    for (int s = 0; s < 4; ++s)
        for (int r = 1; r <= 13; ++r) {
            Card c{r, static_cast<Suit>(s)};
            if (!known(c)) deck.push_back(c);
        }

    const int boardNeeded = 5 - static_cast<int>(board.size());
    const int needed = boardNeeded + 2 * opponents;
    if (needed > static_cast<int>(deck.size())) return 0.0;

    double total = 0.0;
    std::vector<Card> seven;
    for (int sim = 0; sim < sims; ++sim) {
        for (int i = 0; i < needed; ++i) {
            std::size_t j = static_cast<std::size_t>(i) + rng() % (deck.size() - static_cast<std::size_t>(i));
            std::swap(deck[static_cast<std::size_t>(i)], deck[j]);
        }
        std::vector<Card> fullBoard = board;
        for (int i = 0; i < boardNeeded; ++i) fullBoard.push_back(deck[static_cast<std::size_t>(i)]);

        seven = fullBoard;
        seven.push_back(hole[0]);
        seven.push_back(hole[1]);
        const HandScore mine = bestOf(seven);

        bool lost = false;
        int sharing = 1;
        for (int o = 0; o < opponents && !lost; ++o) {
            seven = fullBoard;
            seven.push_back(deck[static_cast<std::size_t>(boardNeeded + 2 * o)]);
            seven.push_back(deck[static_cast<std::size_t>(boardNeeded + 2 * o + 1)]);
            const HandScore theirs = bestOf(seven);
            if (theirs > mine) lost = true;
            else if (theirs == mine) ++sharing;
        }
        if (!lost) total += 1.0 / sharing;
    }
    return total / sims;
}

}  // namespace bj
