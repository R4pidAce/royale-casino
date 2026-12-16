#include "game.hpp"

#include <cmath>
#include <cstdio>

namespace bj {

const char* phaseName(Phase p) {
    switch (p) {
        case Phase::Betting: return "betting";
        case Phase::Insurance: return "insurance";
        case Phase::PlayerTurn: return "player";
        case Phase::Settled: return "settled";
    }
    return "";
}

namespace {
std::string dollars(Money cents) {
    char buf[48];
    std::snprintf(buf, sizeof buf, "$%lld.%02lld", cents / 100, cents % 100);
    return buf;
}
}  // namespace

Game::Game(Rules rules, Money bankroll, std::uint64_t seed)
    : rules_(rules.sanitized()),
      shoe_(rules_.decks, rules_.penetration, seed),
      bankroll_(bankroll),
      seed_(seed) {
    stats_.peakBankroll = bankroll_;
    message_ = "Place your bet";
}

void Game::reset(Rules rules, Money bankroll) {
    rules_ = rules.sanitized();
    shoe_ = Shoe(rules_.decks, rules_.penetration, seed_);
    bankroll_ = bankroll;
    phase_ = Phase::Betting;
    hands_.clear();
    dealer_ = Hand{};
    active_ = 0;
    holeRevealed_ = false;
    shuffledThisRound_ = false;
    runningCount_ = 0;
    lastBet_ = insuranceBet_ = insurancePayout_ = roundNet_ = 0;
    stats_ = Stats{};
    stats_.peakBankroll = bankroll_;
    message_ = "New game - place your bet";
}

Card Game::drawCard(bool counted) {
    const int before = shoe_.shuffles();
    Card c = shoe_.draw();
    if (shoe_.shuffles() != before) {
        runningCount_ = 0;
        shuffledThisRound_ = true;
    }
    if (counted) runningCount_ += c.hiLo();
    return c;
}

void Game::revealHole() {
    if (holeRevealed_) return;
    holeRevealed_ = true;
    runningCount_ += dealer_.cards[1].hiLo();
}

void Game::placeBet(Money amount) {
    if (phase_ != Phase::Betting) throw GameError("Bets can only be placed between rounds");
    if (amount < rules_.minBet) throw GameError("Minimum bet is " + dollars(rules_.minBet));
    if (amount > rules_.maxBet) throw GameError("Maximum bet is " + dollars(rules_.maxBet));
    if (amount > bankroll_) throw GameError("Not enough chips");

    shuffledThisRound_ = false;
    if (shoe_.needsShuffle()) {
        shoe_.shuffle();
        runningCount_ = 0;
        shuffledThisRound_ = true;
    }

    ++round_;
    hands_.assign(1, Hand{});
    dealer_ = Hand{};
    active_ = 0;
    holeRevealed_ = false;
    insuranceBet_ = insurancePayout_ = roundNet_ = 0;
    lastBet_ = amount;
    hands_[0].bet = amount;
    bankroll_ -= amount;

    hands_[0].cards.push_back(drawCard());
    dealer_.cards.push_back(drawCard());
    hands_[0].cards.push_back(drawCard());
    dealer_.cards.push_back(drawCard(false));  // hole card is counted when revealed

    if (rules_.insurance && dealer_.cards[0].isAce()) {
        phase_ = Phase::Insurance;
        message_ = "Dealer shows an Ace - insurance?";
        return;
    }
    peekAndContinue();
}

bool Game::canInsure() const {
    return phase_ == Phase::Insurance && bankroll_ >= hands_[0].bet / 2;
}

void Game::takeInsurance(bool take) {
    if (phase_ != Phase::Insurance) throw GameError("Insurance is not being offered");
    if (take) {
        if (!canInsure()) throw GameError("Not enough chips for insurance");
        insuranceBet_ = hands_[0].bet / 2;
        bankroll_ -= insuranceBet_;
        if (dealer_.blackjack()) {
            insurancePayout_ = insuranceBet_ * 3;  // stake back plus 2:1
            bankroll_ += insurancePayout_;
        }
    }
    peekAndContinue();
}

void Game::peekAndContinue() {
    const int up = dealer_.cards[0].value();
    if ((up == 10 || up == 11) && dealer_.blackjack()) {
        settle();
        return;
    }
    if (hands_[0].blackjack()) {
        settle();
        return;
    }
    phase_ = Phase::PlayerTurn;
    message_ = "Your move";
}

void Game::requirePlayerTurn() const {
    if (phase_ != Phase::PlayerTurn) throw GameError("It is not your turn");
}

bool Game::can(Action a) const {
    if (phase_ != Phase::PlayerTurn) return false;
    const Hand& h = current();
    if (h.done) return false;
    switch (a) {
        case Action::Hit:
        case Action::Stand: return true;
        case Action::Double:
            return h.cards.size() == 2 && bankroll_ >= h.bet && !h.splitAces &&
                   (!h.fromSplit || rules_.doubleAfterSplit);
        case Action::Split:
            return h.cards.size() == 2 && h.cards[0].value() == h.cards[1].value() &&
                   static_cast<int>(hands_.size()) < rules_.maxHands && bankroll_ >= h.bet;
        case Action::Surrender:
            return rules_.surrender && hands_.size() == 1 && h.cards.size() == 2 && !h.fromSplit;
    }
    return false;
}

std::optional<Advice> Game::advice() const {
    if (phase_ != Phase::PlayerTurn) return std::nullopt;
    Options o{can(Action::Double), can(Action::Split), can(Action::Surrender)};
    return advise(current(), dealer_.cards[0], o, rules_);
}

void Game::hit() {
    requirePlayerTurn();
    Hand& h = current();
    h.cards.push_back(drawCard());
    if (h.total() >= 21) h.done = true;
    advance();
}

void Game::stand() {
    requirePlayerTurn();
    current().done = true;
    advance();
}

void Game::doubleDown() {
    requirePlayerTurn();
    if (!can(Action::Double)) throw GameError("Cannot double down on this hand");
    Hand& h = current();
    bankroll_ -= h.bet;
    h.bet *= 2;
    h.doubled = true;
    h.cards.push_back(drawCard());
    h.done = true;
    advance();
}

void Game::split() {
    requirePlayerTurn();
    if (!can(Action::Split)) throw GameError("Cannot split this hand");
    const Hand orig = current();
    const bool aces = orig.cards[0].isAce();

    Hand a, b;
    a.cards = {orig.cards[0]};
    b.cards = {orig.cards[1]};
    a.bet = b.bet = orig.bet;
    a.fromSplit = b.fromSplit = true;
    bankroll_ -= orig.bet;

    a.cards.push_back(drawCard());
    b.cards.push_back(drawCard());
    for (Hand* h : {&a, &b}) {
        if (aces) h->splitAces = true;  // split aces receive one card only
        if (aces || h->total() == 21) h->done = true;
    }

    hands_[active_] = a;
    hands_.insert(hands_.begin() + static_cast<std::ptrdiff_t>(active_) + 1, b);
    advance();
}

void Game::surrender() {
    requirePlayerTurn();
    if (!can(Action::Surrender)) throw GameError("Surrender is not available");
    Hand& h = current();
    h.surrendered = true;
    h.done = true;
    advance();
}

void Game::advance() {
    while (active_ < hands_.size() && hands_[active_].done) ++active_;
    if (active_ >= hands_.size()) settle();
}

void Game::dealerPlay() {
    while (dealer_.total() < 17 || (dealer_.total() == 17 && dealer_.soft() && rules_.dealerHitsSoft17))
        dealer_.cards.push_back(drawCard());
}

void Game::settle() {
    revealHole();

    bool dealerNeeded = false;
    for (const Hand& h : hands_)
        if (!h.bust() && !h.surrendered && !h.blackjack()) dealerNeeded = true;
    if (dealerNeeded) dealerPlay();

    const bool dealerBJ = dealer_.blackjack();
    const int dealerTotal = dealer_.total();
    Money wagered = insuranceBet_;
    Money returned = insurancePayout_;

    for (Hand& h : hands_) {
        if (h.surrendered) {
            h.outcome = Outcome::Surrender;
            h.payout = h.bet / 2;
        } else if (h.bust()) {
            h.outcome = Outcome::Bust;
            h.payout = 0;
        } else if (h.blackjack()) {
            if (dealerBJ) {
                h.outcome = Outcome::Push;
                h.payout = h.bet;
            } else {
                h.outcome = Outcome::Blackjack;
                h.payout = h.bet + static_cast<Money>(std::llround(h.bet * rules_.blackjackPayout));
            }
        } else if (dealerBJ) {
            h.outcome = Outcome::Lose;
            h.payout = 0;
        } else if (dealerTotal > 21 || h.total() > dealerTotal) {
            h.outcome = Outcome::Win;
            h.payout = h.bet * 2;
        } else if (h.total() == dealerTotal) {
            h.outcome = Outcome::Push;
            h.payout = h.bet;
        } else {
            h.outcome = Outcome::Lose;
            h.payout = 0;
        }
        bankroll_ += h.payout;
        wagered += h.bet;
        returned += h.payout;
    }

    roundNet_ = returned - wagered;
    phase_ = Phase::Settled;
    active_ = hands_.size();

    ++stats_.rounds;
    stats_.wagered += wagered;
    stats_.net += roundNet_;
    for (const Hand& h : hands_) {
        switch (h.outcome) {
            case Outcome::Blackjack: ++stats_.handsWon; ++stats_.blackjacks; break;
            case Outcome::Win: ++stats_.handsWon; break;
            case Outcome::Push: ++stats_.handsPushed; break;
            case Outcome::Surrender: ++stats_.surrenders; ++stats_.handsLost; break;
            default: ++stats_.handsLost; break;
        }
    }
    if (roundNet_ > stats_.biggestWin) stats_.biggestWin = roundNet_;
    if (bankroll_ > stats_.peakBankroll) stats_.peakBankroll = bankroll_;
    if (roundNet_ > 0) stats_.bestWinStreak = std::max(stats_.bestWinStreak, ++stats_.winStreak);
    else if (roundNet_ < 0) stats_.winStreak = 0;

    if (hands_.size() == 1) {
        switch (hands_[0].outcome) {
            case Outcome::Blackjack: message_ = "Blackjack! You win " + dollars(roundNet_); break;
            case Outcome::Win: message_ = "You win " + dollars(roundNet_); break;
            case Outcome::Push: message_ = dealerBJ ? "Both have blackjack - push" : "Push"; break;
            case Outcome::Bust: message_ = "Bust! You lose " + dollars(-roundNet_); break;
            case Outcome::Surrender: message_ = "Surrendered - half your bet returned"; break;
            default:
                message_ = dealerBJ ? "Dealer has blackjack" : "Dealer wins";
                break;
        }
        if (dealerBJ && insurancePayout_ > 0 && roundNet_ == 0) message_ = "Dealer blackjack - insurance pays";
    } else {
        message_ = roundNet_ > 0 ? "You win " + dollars(roundNet_)
                   : roundNet_ < 0 ? "You lose " + dollars(-roundNet_)
                                   : "Even - no net change";
    }
}

void Game::nextRound() {
    if (phase_ != Phase::Settled) throw GameError("The round is still in progress");
    phase_ = Phase::Betting;
    hands_.clear();
    dealer_ = Hand{};
    active_ = 0;
    holeRevealed_ = false;
    message_ = bankroll_ < rules_.minBet ? "Out of chips - start a new game" : "Place your bet";
}

}  // namespace bj
