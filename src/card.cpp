#include "card.hpp"

#include <algorithm>

namespace bj {

std::string Card::rankName() const {
    switch (rank) {
        case 1: return "A";
        case 11: return "J";
        case 12: return "Q";
        case 13: return "K";
        default: return std::to_string(rank);
    }
}

char Card::suitChar() const { return "CDHS"[static_cast<int>(suit)]; }

static std::uint64_t makeSeed(std::uint64_t seed) {
    if (seed != 0) return seed;
    std::random_device rd;
    return (static_cast<std::uint64_t>(rd()) << 32) ^ rd();
}

Shoe::Shoe(int decks, double penetration, std::uint64_t seed)
    : decks_(decks), penetration_(penetration), rng_(makeSeed(seed)) {
    shuffle();
}

void Shoe::shuffle() {
    cards_.clear();
    cards_.reserve(static_cast<std::size_t>(decks_) * 52);
    for (int d = 0; d < decks_; ++d)
        for (int s = 0; s < 4; ++s)
            for (int r = 1; r <= 13; ++r) cards_.push_back(Card{r, static_cast<Suit>(s)});
    std::shuffle(cards_.begin(), cards_.end(), rng_);
    pos_ = 0;
    cut_ = static_cast<std::size_t>(static_cast<double>(cards_.size()) * penetration_);
    ++shuffles_;
}

Card Shoe::draw() {
    if (pos_ >= cards_.size()) shuffle();  // safety net if a round outlasts the shoe
    return cards_[pos_++];
}

void Shoe::rig(std::vector<Card> order) {
    cards_ = std::move(order);
    pos_ = 0;
    cut_ = cards_.size() + 1;
}

double Shoe::decksLeft() const { return std::max(0.25, cardsLeft() / 52.0); }

}  // namespace bj
