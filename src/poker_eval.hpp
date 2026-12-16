#pragma once

#include <cstdint>
#include <random>
#include <string>
#include <vector>

#include "card.hpp"

namespace bj {

// A comparable hand strength: category in bits 20+, then five tiebreak ranks of 4 bits each.
using HandScore = std::uint32_t;

HandScore evaluate5(const Card* cards);
// Best five-card hand from 5-7 cards.
HandScore bestOf(const std::vector<Card>& cards);
int handCategory(HandScore score);
std::string handName(HandScore score);

// Probability (0-1) that `hole` wins at showdown against `opponents` random hands, sharing
// ties. Unknown board cards are dealt randomly. Uses `sims` Monte Carlo trials.
double estimateEquity(const Card* hole, const std::vector<Card>& board, int opponents, int sims,
                      std::mt19937_64& rng);

}  // namespace bj
