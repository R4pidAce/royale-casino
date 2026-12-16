#pragma once

#include <optional>
#include <vector>

#include "card.hpp"
#include "errors.hpp"
#include "hand.hpp"
#include "rules.hpp"
#include "strategy.hpp"

namespace bj {

enum class Phase { Betting, Insurance, PlayerTurn, Settled };

const char* phaseName(Phase p);

struct Stats {
    long long rounds = 0;
    long long handsWon = 0;
    long long handsLost = 0;
    long long handsPushed = 0;
    long long blackjacks = 0;
    long long surrenders = 0;
    Money wagered = 0;
    Money net = 0;
    Money biggestWin = 0;
    Money peakBankroll = 0;
    int winStreak = 0;
    int bestWinStreak = 0;
};

class Game {
public:
    explicit Game(Rules rules = {}, Money bankroll = 100000, std::uint64_t seed = 0);

    void reset(Rules rules, Money bankroll);

    void placeBet(Money amount);
    void takeInsurance(bool take);
    void hit();
    void stand();
    void doubleDown();
    void split();
    void surrender();
    void nextRound();

    bool can(Action a) const;
    bool canInsure() const;
    std::optional<Advice> advice() const;

    Phase phase() const { return phase_; }
    const Rules& rules() const { return rules_; }
    const Stats& stats() const { return stats_; }
    Money bankroll() const { return bankroll_; }
    Money lastBet() const { return lastBet_; }
    Money roundNet() const { return roundNet_; }
    Money insuranceBet() const { return insuranceBet_; }
    Money insurancePayout() const { return insurancePayout_; }
    const std::string& message() const { return message_; }
    long long round() const { return round_; }
    const std::vector<Hand>& hands() const { return hands_; }
    const Hand& dealer() const { return dealer_; }
    bool holeRevealed() const { return holeRevealed_; }
    std::size_t activeIndex() const { return active_; }
    bool shuffledThisRound() const { return shuffledThisRound_; }
    int runningCount() const { return runningCount_; }
    double trueCount() const { return runningCount_ / shoe_.decksLeft(); }
    Shoe& shoe() { return shoe_; }
    const Shoe& shoe() const { return shoe_; }

private:
    Card drawCard(bool counted = true);
    void revealHole();
    void peekAndContinue();
    void advance();
    void dealerPlay();
    void settle();
    Hand& current() { return hands_[active_]; }
    const Hand& current() const { return hands_[active_]; }
    void requirePlayerTurn() const;

    Rules rules_;
    Shoe shoe_;
    Money bankroll_;
    Phase phase_ = Phase::Betting;
    std::vector<Hand> hands_;
    Hand dealer_;
    std::size_t active_ = 0;
    bool holeRevealed_ = false;
    bool shuffledThisRound_ = false;
    int runningCount_ = 0;
    Money lastBet_ = 0;
    Money insuranceBet_ = 0;
    Money insurancePayout_ = 0;
    Money roundNet_ = 0;
    long long round_ = 0;
    std::string message_;
    Stats stats_;
    std::uint64_t seed_;
};

}  // namespace bj
