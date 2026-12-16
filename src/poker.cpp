#include "poker.hpp"

#include <algorithm>
#include <cmath>

namespace bj {

const char* pokerPhaseName(PokerPhase p) {
    switch (p) {
        case PokerPhase::Idle: return "idle";
        case PokerPhase::Preflop: return "preflop";
        case PokerPhase::Flop: return "flop";
        case PokerPhase::Turn: return "turn";
        case PokerPhase::River: return "river";
        case PokerPhase::Showdown: return "showdown";
    }
    return "";
}

namespace {

struct Persona {
    const char* name;
    double aggression;
    double bluff;
};
const Persona kBots[] = {{"NOVA", 0.55, 0.10}, {"ATLAS", 0.78, 0.18}, {"ECHO", 0.35, 0.05}, {"VEGA", 0.65, 0.14}};

std::uint64_t makeSeed(std::uint64_t seed) {
    if (seed != 0) return seed;
    std::random_device rd;
    return (static_cast<std::uint64_t>(rd()) << 32) ^ rd();
}

std::string chips(Money n) { return std::to_string(n); }

}  // namespace

Poker::Poker(int bots, Money stack, std::uint64_t seed) : rng_(makeSeed(seed)), deck_(1, 1.0, seed) {
    reset(bots, stack);
}

void Poker::reset(int bots, Money stack) {
    bots = std::clamp(bots, 1, 4);
    stack = std::clamp<Money>(stack, 1000, 1000000);

    seats_.clear();
    PokerSeat me;
    me.name = "YOU";
    me.human = true;
    me.stack = stack;
    seats_.push_back(me);
    for (int i = 0; i < bots; ++i) {
        PokerSeat bot;
        bot.name = kBots[i].name;
        bot.aggression = kBots[i].aggression;
        bot.bluff = kBots[i].bluff;
        bot.stack = stack;
        seats_.push_back(bot);
    }

    startStack_ = stack;
    bigBlind_ = std::max<Money>(2, stack / 100);
    smallBlind_ = std::max<Money>(1, bigBlind_ / 2);
    currentBet_ = 0;
    minRaise_ = bigBlind_;
    board_.clear();
    pots_.clear();
    phase_ = PokerPhase::Idle;
    stats_ = PokerStats{};
    button_ = sbSeat_ = bbSeat_ = toAct_ = -1;
    handNo_ = 0;
    log_.clear();
    logCount_ = 0;
    note("Welcome to the table. Blinds " + chips(smallBlind_) + "/" + chips(bigBlind_));
}

void Poker::note(const std::string& text) {
    log_.push_back(text);
    ++logCount_;
    if (log_.size() > 120) log_.erase(log_.begin());
}

int Poker::next(int from) const {
    const int n = static_cast<int>(seats_.size());
    for (int k = 1; k <= n; ++k) {
        const int i = ((from + k) % n + n) % n;
        if (!seats_[static_cast<std::size_t>(i)].out) return i;
    }
    return from;
}

bool Poker::inHand(int i) const {
    const PokerSeat& s = seats_[static_cast<std::size_t>(i)];
    return !s.out && !s.folded;
}
bool Poker::canAct(int i) const { return inHand(i) && !seats_[static_cast<std::size_t>(i)].allIn; }
bool Poker::pending(int i) const {
    const PokerSeat& s = seats_[static_cast<std::size_t>(i)];
    return canAct(i) && (!s.acted || s.bet < currentBet_);
}

int Poker::findPending(int start) const {
    const int n = static_cast<int>(seats_.size());
    for (int k = 0; k < n; ++k) {
        const int i = (start + k) % n;
        if (pending(i)) return i;
    }
    return -1;
}

int Poker::countInHand() const {
    int count = 0;
    for (int i = 0; i < static_cast<int>(seats_.size()); ++i) count += inHand(i) ? 1 : 0;
    return count;
}

Money Poker::totalPot() const {
    Money total = 0;
    for (const PokerSeat& s : seats_) total += s.committed;
    return total;
}

bool Poker::botTurn() const {
    return handInProgress() && toAct_ >= 0 && !seats_[static_cast<std::size_t>(toAct_)].human;
}
bool Poker::humanTurn() const { return handInProgress() && toAct_ == 0; }

bool Poker::gameOver() const {
    if (seats_.empty() || handInProgress()) return false;
    const bool botsAlive = std::any_of(seats_.begin() + 1, seats_.end(), [](const PokerSeat& s) { return s.stack > 0; });
    return seats_[0].stack <= 0 || !botsAlive;
}
bool Poker::humanWonGame() const { return gameOver() && seats_[0].stack > 0; }

void Poker::postBlind(int seat, Money amount, const char* label) {
    PokerSeat& s = seats_[static_cast<std::size_t>(seat)];
    const Money pay = std::min(amount, s.stack);
    s.stack -= pay;
    s.bet = s.committed = pay;
    if (s.stack == 0) s.allIn = true;
    s.lastAction = std::string(label) + " " + chips(pay);
}

void Poker::deal() {
    if (gameOver()) throw GameError("Game over - start a new game");
    if (handInProgress()) throw GameError("A hand is already in progress");

    for (PokerSeat& s : seats_)
        if (s.stack <= 0) s.out = true;
    const int n = static_cast<int>(seats_.size());
    int alive = 0;
    for (const PokerSeat& s : seats_) alive += s.out ? 0 : 1;

    button_ = next(button_);
    ++handNo_;
    board_.clear();
    pots_.clear();
    for (PokerSeat& s : seats_) {
        s.bet = s.committed = s.won = 0;
        s.folded = s.out;
        s.allIn = s.acted = s.dealt = s.revealed = false;
        s.score = 0;
        s.lastAction = s.out ? "Out" : "";
    }

    if (!rigged_) deck_.shuffle();
    for (int round = 0; round < 2; ++round)
        for (int k = 1; k <= n; ++k) {
            PokerSeat& s = seats_[static_cast<std::size_t>((button_ + k) % n)];
            if (s.out) continue;
            s.hole[round] = deck_.draw();
            s.dealt = true;
        }

    // Heads-up, the dealer posts the small blind and acts first before the flop.
    if (alive == 2) {
        sbSeat_ = button_;
        bbSeat_ = next(button_);
    } else {
        sbSeat_ = next(button_);
        bbSeat_ = next(sbSeat_);
    }
    postBlind(sbSeat_, smallBlind_, "SB");
    postBlind(bbSeat_, bigBlind_, "BB");
    currentBet_ = bigBlind_;
    minRaise_ = bigBlind_;
    phase_ = PokerPhase::Preflop;
    note("--- Hand #" + std::to_string(handNo_) + " ---");

    toAct_ = findPending(alive == 2 ? button_ : next(bbSeat_));
    if (toAct_ < 0) endStreet();
}

void Poker::applyAction(int i, PokerAction a, Money amount) {
    if (!handInProgress()) throw GameError("There is no hand in progress");
    if (i != toAct_) throw GameError("It is not your turn");

    PokerSeat& s = seats_[static_cast<std::size_t>(i)];
    const Money toCall = currentBet_ - s.bet;
    const std::string who = s.human ? "You" : s.name;
    const bool me = s.human;

    switch (a) {
        case PokerAction::Fold:
            s.folded = true;
            s.acted = true;
            s.lastAction = "Fold";
            note(who + (me ? " fold" : " folds"));
            break;
        case PokerAction::Check:
            if (toCall > 0) throw GameError("You cannot check - there is a bet to call");
            s.acted = true;
            s.lastAction = "Check";
            note(who + (me ? " check" : " checks"));
            break;
        case PokerAction::Call: {
            if (toCall <= 0) throw GameError("There is nothing to call");
            const Money pay = std::min(toCall, s.stack);
            s.stack -= pay;
            s.bet += pay;
            s.committed += pay;
            s.acted = true;
            if (s.stack == 0) s.allIn = true;
            s.lastAction = s.allIn ? "All-in " + chips(s.bet) : "Call " + chips(pay);
            note(who + (me ? " call " : " calls ") + chips(pay) + (s.allIn ? " (all-in)" : ""));
            break;
        }
        case PokerAction::Raise: {
            const Money maxTo = s.bet + s.stack;
            if (maxTo <= currentBet_) throw GameError("You do not have enough chips to raise - call instead");
            amount = std::min(amount, maxTo);
            const Money minTo = std::min(currentBet_ + minRaise_, maxTo);
            if (amount < minTo) throw GameError("The minimum raise is to " + chips(minTo));

            const bool opening = currentBet_ == 0;
            const Money pay = amount - s.bet;
            s.stack -= pay;
            s.bet = amount;
            s.committed += pay;
            const Money raiseSize = amount - currentBet_;
            if (raiseSize >= minRaise_) {  // a full raise re-opens the betting for everyone
                minRaise_ = raiseSize;
                for (int j = 0; j < static_cast<int>(seats_.size()); ++j)
                    if (j != i) seats_[static_cast<std::size_t>(j)].acted = false;
            }
            currentBet_ = amount;
            s.acted = true;
            if (s.stack == 0) s.allIn = true;
            const std::string what = s.allIn ? "All-in " + chips(amount)
                                     : opening ? "Bet " + chips(amount)
                                               : "Raise to " + chips(amount);
            s.lastAction = what;
            if (s.allIn) note(who + (me ? " go all-in for " : " goes all-in for ") + chips(amount));
            else if (opening) note(who + (me ? " bet " : " bets ") + chips(amount));
            else note(who + (me ? " raise to " : " raises to ") + chips(amount));
            break;
        }
    }
    proceed(i);
}

void Poker::proceed(int from) {
    if (countInHand() == 1) {
        awardUncontested();
        return;
    }
    const int n = static_cast<int>(seats_.size());
    const int nxt = findPending((from + 1) % n);
    if (nxt < 0) endStreet();
    else toAct_ = nxt;
}

void Poker::dealStreet() {
    switch (phase_) {
        case PokerPhase::Preflop:
            for (int i = 0; i < 3; ++i) board_.push_back(deck_.draw());
            phase_ = PokerPhase::Flop;
            note("--- Flop ---");
            break;
        case PokerPhase::Flop:
            board_.push_back(deck_.draw());
            phase_ = PokerPhase::Turn;
            note("--- Turn ---");
            break;
        case PokerPhase::Turn:
            board_.push_back(deck_.draw());
            phase_ = PokerPhase::River;
            note("--- River ---");
            break;
        default: break;
    }
}

void Poker::endStreet() {
    for (PokerSeat& s : seats_) {
        s.bet = 0;
        s.acted = false;
        if (!s.folded && !s.allIn && !s.out) s.lastAction.clear();
    }
    currentBet_ = 0;
    minRaise_ = bigBlind_;
    toAct_ = -1;

    if (phase_ == PokerPhase::River) {
        showdown();
        return;
    }
    dealStreet();

    int able = 0;
    for (int i = 0; i < static_cast<int>(seats_.size()); ++i) able += canAct(i) ? 1 : 0;
    if (able <= 1) {  // everyone else is all-in: deal out the remaining cards
        while (phase_ != PokerPhase::River) dealStreet();
        showdown();
        return;
    }
    toAct_ = findPending((button_ + 1) % static_cast<int>(seats_.size()));
}

std::vector<PokerPot> Poker::buildPots() const {
    std::vector<Money> levels;
    for (const PokerSeat& s : seats_)
        if (s.committed > 0) levels.push_back(s.committed);
    std::sort(levels.begin(), levels.end());
    levels.erase(std::unique(levels.begin(), levels.end()), levels.end());

    std::vector<PokerPot> pots;
    Money prev = 0;
    for (Money level : levels) {
        PokerPot pot;
        for (const PokerSeat& s : seats_) pot.amount += std::max<Money>(0, std::min(s.committed, level) - prev);
        for (int i = 0; i < static_cast<int>(seats_.size()); ++i)
            if (inHand(i) && seats_[static_cast<std::size_t>(i)].committed >= level) pot.eligible.push_back(i);
        prev = level;

        if (pot.eligible.empty()) {  // only folded players paid for this layer
            if (!pots.empty()) {
                pots.back().amount += pot.amount;
                continue;
            }
            for (int i = 0; i < static_cast<int>(seats_.size()); ++i)
                if (inHand(i)) pot.eligible.push_back(i);
        }
        if (!pots.empty() && pots.back().eligible == pot.eligible) pots.back().amount += pot.amount;
        else pots.push_back(std::move(pot));
    }
    return pots;
}

void Poker::showdown() {
    phase_ = PokerPhase::Showdown;
    toAct_ = -1;
    const int n = static_cast<int>(seats_.size());

    for (PokerSeat& s : seats_) {
        if (s.out || s.folded) continue;
        std::vector<Card> cards(board_);
        cards.push_back(s.hole[0]);
        cards.push_back(s.hole[1]);
        s.score = bestOf(cards);
        s.revealed = true;
    }

    pots_ = buildPots();
    for (PokerPot& pot : pots_) {
        HandScore best = 0;
        for (int e : pot.eligible) best = std::max(best, seats_[static_cast<std::size_t>(e)].score);
        for (int e : pot.eligible)
            if (seats_[static_cast<std::size_t>(e)].score == best) pot.winners.push_back(e);
        // Odd chips go to the winner closest to the left of the dealer.
        std::sort(pot.winners.begin(), pot.winners.end(),
                  [&](int a, int b) { return (a - button_ - 1 + n) % n < (b - button_ - 1 + n) % n; });

        const Money share = pot.amount / static_cast<Money>(pot.winners.size());
        Money remainder = pot.amount % static_cast<Money>(pot.winners.size());
        for (int w : pot.winners) {
            PokerSeat& s = seats_[static_cast<std::size_t>(w)];
            const Money gain = share + (remainder > 0 ? 1 : 0);
            if (remainder > 0) --remainder;
            s.stack += gain;
            s.won += gain;
        }

        if (pot.eligible.size() > 1) {
            std::string names;
            for (std::size_t k = 0; k < pot.winners.size(); ++k)
                names += (k ? " & " : "") + seats_[static_cast<std::size_t>(pot.winners[k])].name;
            const bool humanOnly = pot.winners.size() == 1 && pot.winners[0] == 0;
            note(names + (pot.winners.size() > 1 ? " split " : humanOnly ? " win " : " wins ") + chips(pot.amount) +
                 " with " + handName(best));
        }
    }
    finishHand();
}

void Poker::awardUncontested() {
    int winner = 0;
    for (int i = 0; i < static_cast<int>(seats_.size()); ++i)
        if (inHand(i)) winner = i;
    PokerSeat& w = seats_[static_cast<std::size_t>(winner)];
    const Money pot = totalPot();
    w.stack += pot;
    w.won = pot;
    pots_.assign(1, PokerPot{pot, {winner}, {winner}});
    phase_ = PokerPhase::Showdown;
    toAct_ = -1;
    note(w.name + (winner == 0 ? " win " : " wins ") + chips(pot) + " - everyone else folded");
    finishHand();
}

void Poker::finishHand() {
    const PokerSeat& me = seats_[0];
    ++stats_.hands;
    if (me.won > 0) ++stats_.handsWon;
    stats_.biggestWin = std::max(stats_.biggestWin, me.won - me.committed);
    if (me.revealed && me.score > stats_.bestScore) {
        stats_.bestScore = me.score;
        stats_.bestHand = handName(me.score);
    }
    for (PokerSeat& s : seats_) {
        if (!s.out && s.stack <= 0) {
            s.out = true;
            note(s.human ? "You are out of chips" : s.name + " is eliminated");
        }
    }
}

Poker::Decision Poker::decide(int i) {
    PokerSeat& s = seats_[static_cast<std::size_t>(i)];
    std::uniform_real_distribution<double> U(0.0, 1.0);

    const int opponents = countInHand() - 1;
    const double equity = estimateEquity(s.hole, board_, opponents, 400, rng_);
    const double e = std::clamp(equity + (U(rng_) - 0.5) * 0.08, 0.0, 1.0);
    const double base = 1.0 / (opponents + 1);
    const double edge = (e - base) / (1.0 - base);  // how far above an even share of the pot

    const Money pot = totalPot();
    const Money toCall = std::min(currentBet_ - s.bet, s.stack);
    const Money maxTo = s.bet + s.stack;
    const Money minTo = std::min(currentBet_ + minRaise_, maxTo);
    const bool canRaise = maxTo > currentBet_;
    const double a = s.aggression;

    auto raiseTo = [&](double fraction) {
        Money target = currentBet_ + std::max(minRaise_, static_cast<Money>(std::llround(fraction * static_cast<double>(pot + toCall))));
        target = (target + smallBlind_ - 1) / smallBlind_ * smallBlind_;
        target = std::clamp(target, minTo, maxTo);
        if (maxTo - target < 2 * bigBlind_) target = maxTo;  // do not leave a tiny stack behind
        return Decision{PokerAction::Raise, target};
    };

    if (toCall == 0) {
        if (canRaise) {
            if (edge > 0.55 - 0.25 * a) return raiseTo(0.5 + 0.5 * U(rng_));
            if (edge > 0.25 - 0.10 * a && U(rng_) < 0.3 + 0.4 * a) return raiseTo(0.35 + 0.25 * U(rng_));
            if (U(rng_) < s.bluff * (opponents <= 2 ? 1.0 : 0.5)) return raiseTo(0.5);
        }
        return {PokerAction::Check, 0};
    }

    const double potOdds = static_cast<double>(toCall) / static_cast<double>(pot + toCall);
    if (canRaise && edge > 0.60 - 0.25 * a && U(rng_) < 0.4 + 0.5 * a) return raiseTo(0.6 + 0.4 * U(rng_));

    double needed = potOdds * 0.92 + 0.01;
    if (toCall * 2 >= s.stack) needed = potOdds + 0.08;  // committing half a stack needs a real hand
    if (e > needed) return {PokerAction::Call, 0};
    if (toCall * 10 <= pot * 3 && U(rng_) < s.bluff * 0.6) return {PokerAction::Call, 0};
    return {PokerAction::Fold, 0};
}

void Poker::botStep() {
    if (!botTurn()) return;
    const int i = toAct_;
    const Decision d = decide(i);
    try {
        applyAction(i, d.action, d.amount);
    } catch (const GameError&) {
        const bool free = seats_[static_cast<std::size_t>(i)].bet >= currentBet_;
        applyAction(i, free ? PokerAction::Check : PokerAction::Fold, 0);
    }
}

}  // namespace bj
