#pragma once

#include <cstdint>
#include <random>
#include <string>
#include <vector>

#include "card.hpp"
#include "errors.hpp"
#include "poker_eval.hpp"
#include "rules.hpp"

namespace bj {

// Poker amounts are whole chips (not cents), stored in the shared Money type.
enum class PokerPhase { Idle, Preflop, Flop, Turn, River, Showdown };
enum class PokerAction { Fold, Check, Call, Raise };

const char* pokerPhaseName(PokerPhase p);

struct PokerSeat {
    std::string name;
    bool human = false;
    bool out = false;  // busted out of the game
    Money stack = 0;
    Money bet = 0;        // chips put in during the current betting round
    Money committed = 0;  // chips put in during the whole hand
    bool folded = false;
    bool allIn = false;
    bool acted = false;
    bool dealt = false;
    bool revealed = false;
    Card hole[2];
    HandScore score = 0;
    Money won = 0;
    std::string lastAction;
    double aggression = 0.5;
    double bluff = 0.1;
};

struct PokerPot {
    Money amount = 0;
    std::vector<int> eligible;
    std::vector<int> winners;
};

struct PokerStats {
    long long hands = 0;
    long long handsWon = 0;
    Money biggestWin = 0;
    std::string bestHand;
    HandScore bestScore = 0;
};

// No-limit Texas Hold'em: seat 0 is the human, the rest are computer players.
class Poker {
public:
    explicit Poker(int bots = 3, Money stack = 10000, std::uint64_t seed = 0);

    void reset(int bots, Money stack);
    void deal();                                           // start the next hand
    void applyAction(int seat, PokerAction a, Money amount = 0);  // amount = total bet this round for Raise
    void act(PokerAction a, Money amount = 0) { applyAction(0, a, amount); }  // the human
    void botStep();                                        // let the bot whose turn it is act

    bool botTurn() const;
    bool humanTurn() const;
    bool handInProgress() const { return phase_ >= PokerPhase::Preflop && phase_ <= PokerPhase::River; }
    bool gameOver() const;
    bool humanWonGame() const;

    PokerPhase phase() const { return phase_; }
    const std::vector<PokerSeat>& seats() const { return seats_; }
    PokerSeat& seat(int i) { return seats_[static_cast<std::size_t>(i)]; }
    const std::vector<Card>& board() const { return board_; }
    const std::vector<PokerPot>& pots() const { return pots_; }
    const PokerStats& stats() const { return stats_; }
    Money smallBlind() const { return smallBlind_; }
    Money bigBlind() const { return bigBlind_; }
    Money startStack() const { return startStack_; }
    Money currentBet() const { return currentBet_; }
    Money minRaise() const { return minRaise_; }
    Money totalPot() const;
    int button() const { return button_; }
    int smallBlindSeat() const { return sbSeat_; }
    int bigBlindSeat() const { return bbSeat_; }
    int toAct() const { return toAct_; }
    int handNumber() const { return handNo_; }
    int countInHand() const;
    const std::vector<std::string>& log() const { return log_; }
    long long logCount() const { return logCount_; }

    // For tests: skip the shuffle so the deck can be set with deck().rig().
    Shoe& deck() { return deck_; }
    void setRigged(bool rigged) { rigged_ = rigged; }

private:
    struct Decision {
        PokerAction action;
        Money amount;
    };

    int next(int from) const;                 // next non-busted seat after `from`
    bool inHand(int i) const;
    bool canAct(int i) const;
    bool pending(int i) const;
    int findPending(int start) const;
    void postBlind(int seat, Money amount, const char* label);
    void proceed(int from);
    void endStreet();
    void dealStreet();
    void showdown();
    void awardUncontested();
    void finishHand();
    std::vector<PokerPot> buildPots() const;
    Decision decide(int seat);
    void note(const std::string& text);

    std::mt19937_64 rng_;
    Shoe deck_;
    bool rigged_ = false;
    std::vector<PokerSeat> seats_;
    std::vector<Card> board_;
    std::vector<PokerPot> pots_;
    PokerPhase phase_ = PokerPhase::Idle;
    PokerStats stats_;
    Money smallBlind_ = 50, bigBlind_ = 100, startStack_ = 10000;
    Money currentBet_ = 0, minRaise_ = 100;
    int button_ = -1, sbSeat_ = -1, bbSeat_ = -1, toAct_ = -1, handNo_ = 0;
    std::vector<std::string> log_;
    long long logCount_ = 0;
};

}  // namespace bj
