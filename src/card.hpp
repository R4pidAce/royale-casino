#pragma once

#include <cstdint>
#include <random>
#include <string>
#include <vector>

namespace bj {

enum class Suit : int { Clubs, Diamonds, Hearts, Spades };

struct Card {
    int rank = 1;  // 1 = Ace, 2-10, 11 = Jack, 12 = Queen, 13 = King
    Suit suit = Suit::Spades;

    bool isAce() const { return rank == 1; }
    int value() const { return rank == 1 ? 11 : (rank >= 10 ? 10 : rank); }
    // Hi-Lo card counting value.
    int hiLo() const {
        if (rank >= 2 && rank <= 6) return 1;
        if (rank == 1 || rank >= 10) return -1;
        return 0;
    }
    std::string rankName() const;
    char suitChar() const;  // 'C', 'D', 'H' or 'S'
};

class Shoe {
public:
    Shoe(int decks, double penetration, std::uint64_t seed = 0);

    Card draw();
    void shuffle();
    bool needsShuffle() const { return pos_ >= cut_; }
    // Replaces the shoe with a fixed card order (used by tests).
    void rig(std::vector<Card> order);

    int cardsLeft() const { return static_cast<int>(cards_.size() - pos_); }
    int totalCards() const { return static_cast<int>(cards_.size()); }
    double decksLeft() const;
    int shuffles() const { return shuffles_; }

private:
    int decks_;
    double penetration_;
    std::mt19937_64 rng_;
    std::vector<Card> cards_;
    std::size_t pos_ = 0;
    std::size_t cut_ = 0;
    int shuffles_ = 0;
};

}  // namespace bj
