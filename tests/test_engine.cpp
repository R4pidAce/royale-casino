#include <cmath>
#include <iostream>
#include <string>

#include "../src/game.hpp"
#include "../src/json.hpp"
#include "../src/poker.hpp"
#include "../src/roulette.hpp"
#include "../src/simulator.hpp"

using namespace bj;

namespace {

int failures = 0;
int checks = 0;

#define CHECK(cond)                                                                \
    do {                                                                           \
        ++checks;                                                                  \
        if (!(cond)) {                                                             \
            ++failures;                                                            \
            std::cerr << "FAIL " << __FILE__ << ":" << __LINE__ << "  " #cond "\n"; \
        }                                                                          \
    } while (0)

Card C(int rank, Suit s = Suit::Spades) { return Card{rank, s}; }

Hand handOf(std::initializer_list<int> ranks) {
    Hand h;
    for (int r : ranks) h.cards.push_back(C(r));
    return h;
}

// Deal order is: player, dealer up, player, dealer hole, then draws.
Game riggedGame(std::vector<int> ranks, Rules rules = {}) {
    Game g(rules, 100000, 1);
    std::vector<Card> order;
    for (int r : ranks) order.push_back(C(r));
    g.shoe().rig(order);
    return g;
}

void testHands() {
    CHECK(handOf({1, 13}).total() == 21);
    CHECK(handOf({1, 13}).blackjack());
    CHECK(handOf({1, 6}).soft());
    CHECK(handOf({1, 6}).total() == 17);
    CHECK(handOf({1, 6, 10}).total() == 17);
    CHECK(!handOf({1, 6, 10}).soft());
    CHECK(handOf({1, 1, 9}).total() == 21);
    CHECK(!handOf({7, 7, 7}).blackjack());
    CHECK(handOf({10, 6, 8}).bust());
    Hand split = handOf({1, 13});
    split.fromSplit = true;
    CHECK(!split.blackjack());
}

void testBlackjackPayout() {
    Game g = riggedGame({1, 5, 13, 9});
    g.placeBet(1000);
    CHECK(g.phase() == Phase::Settled);
    CHECK(g.hands()[0].outcome == Outcome::Blackjack);
    CHECK(g.bankroll() == 100000 + 1500);
}

void testSixToFive() {
    Rules r;
    r.blackjackPayout = 1.2;
    Game g = riggedGame({1, 5, 13, 9}, r);
    g.placeBet(1000);
    CHECK(g.bankroll() == 100000 + 1200);
}

void testInsurance() {
    Game g = riggedGame({9, 1, 7, 13});
    g.placeBet(1000);
    CHECK(g.phase() == Phase::Insurance);
    g.takeInsurance(true);
    CHECK(g.phase() == Phase::Settled);
    CHECK(g.dealer().blackjack());
    CHECK(g.bankroll() == 100000);  // lost the bet, insurance paid 2:1
    CHECK(g.roundNet() == 0);

    Game h = riggedGame({9, 1, 7, 5, 10});  // dealer has A+5, no blackjack
    h.placeBet(1000);
    h.takeInsurance(true);
    CHECK(h.phase() == Phase::PlayerTurn);
    CHECK(h.insuranceBet() == 500);
    CHECK(h.bankroll() == 100000 - 1000 - 500);
}

void testBustAndSettlement() {
    Game g = riggedGame({10, 10, 6, 7, 13});
    g.placeBet(1000);
    CHECK(g.phase() == Phase::PlayerTurn);
    g.hit();
    CHECK(g.phase() == Phase::Settled);
    CHECK(g.hands()[0].outcome == Outcome::Bust);
    CHECK(g.bankroll() == 100000 - 1000);
    CHECK(g.stats().handsLost == 1);
}

void testSplitAndDouble() {
    Game g = riggedGame({8, 6, 8, 10, 3, 2, 10, 9, 2});
    g.placeBet(1000);
    CHECK(g.can(Action::Split));
    g.split();
    CHECK(g.hands().size() == 2);
    CHECK(g.can(Action::Double));
    g.doubleDown();
    g.doubleDown();
    CHECK(g.phase() == Phase::Settled);
    CHECK(g.dealer().total() == 18);
    CHECK(g.hands()[0].total() == 21);
    CHECK(g.hands()[1].total() == 19);
    CHECK(g.roundNet() == 4000);
    CHECK(g.bankroll() == 100000 + 4000);
}

void testSplitAcesGetOneCard() {
    Game g = riggedGame({1, 6, 1, 10, 5, 9, 4});
    g.placeBet(1000);
    g.split();
    CHECK(g.phase() == Phase::Settled);  // both hands auto-complete
    CHECK(g.hands()[0].cards.size() == 2 && g.hands()[1].cards.size() == 2);
    CHECK(g.hands()[0].outcome != Outcome::Blackjack);
}

void testSurrender() {
    Game g = riggedGame({10, 10, 6, 7});
    g.placeBet(1000);
    CHECK(g.can(Action::Surrender));
    g.surrender();
    CHECK(g.hands()[0].outcome == Outcome::Surrender);
    CHECK(g.bankroll() == 100000 - 500);
}

void testDealerSoft17() {
    // Dealer shows A,6 (soft 17) and draws a 4 only when hitting soft 17.
    Rules s17;
    Game a = riggedGame({10, 1, 9, 6, 4, 10}, s17);
    a.placeBet(1000);
    a.takeInsurance(false);
    a.stand();
    CHECK(a.dealer().cards.size() == 2);

    Rules h17;
    h17.dealerHitsSoft17 = true;
    Game b = riggedGame({10, 1, 9, 6, 4, 10}, h17);
    b.placeBet(1000);
    b.takeInsurance(false);
    b.stand();
    CHECK(b.dealer().cards.size() == 3);
    CHECK(b.dealer().total() == 21);
}

void testBetValidation() {
    Game g;
    bool threw = false;
    try { g.placeBet(1); } catch (const GameError&) { threw = true; }
    CHECK(threw);
    threw = false;
    try { g.placeBet(10'000'000); } catch (const GameError&) { threw = true; }
    CHECK(threw);
    threw = false;
    try { g.hit(); } catch (const GameError&) { threw = true; }
    CHECK(threw);
}

void testStrategy() {
    Rules r;
    Options all{true, true, true};
    Options noSplit{true, false, true};
    CHECK(advise(handOf({1, 1}), C(10), all, r).action == Action::Split);
    CHECK(advise(handOf({10, 13}), C(6), noSplit, r).action == Action::Stand);
    CHECK(advise(handOf({5, 6}), C(6), noSplit, r).action == Action::Double);
    CHECK(advise(handOf({10, 6}), C(10), noSplit, r).action == Action::Surrender);
    CHECK(advise(handOf({10, 6}), C(10), Options{true, false, false}, r).action == Action::Hit);
    CHECK(advise(handOf({1, 7}), C(9), noSplit, r).action == Action::Hit);
    CHECK(advise(handOf({1, 7}), C(6), noSplit, r).action == Action::Double);
    CHECK(advise(handOf({1, 7}), C(6), Options{false, false, false}, r).action == Action::Stand);
    CHECK(advise(handOf({9, 3}), C(2), noSplit, r).action == Action::Hit);
    CHECK(advise(handOf({10, 2}), C(5), noSplit, r).action == Action::Stand);
}

void testCounting() {
    Game g = riggedGame({2, 10, 3, 5});  // player 2,3 (+2), dealer up 10 (-1), hole hidden
    g.placeBet(1000);
    CHECK(g.runningCount() == 1);
    g.stand();  // dealer reveals 5 (+1) and plays: 15 -> draws from the rigged shoe
    CHECK(g.holeRevealed());
}

void testSimulationHouseEdge() {
    SimResult s = simulate(Rules{}, 300000, 12345);
    const double rtp = s.returnToPlayer();
    std::cout << "  simulated return to player: " << rtp * 100 << "%\n";
    CHECK(rtp > 0.985 && rtp < 1.01);
    CHECK(s.rounds == 300000);
}

void testJson() {
    JsonWriter w;
    w.beginObject().field("a", 1).field("b", "x\"y").key("c").beginArray().value(true).null().value(2.5).endArray();
    w.endObject();
    CHECK(w.str() == "{\"a\":1,\"b\":\"x\\\"y\",\"c\":[true,null,2.500000]}");
}

// ---------------------------------------------------------------- roulette

void testRouletteBetValidation() {
    CHECK(Roulette::isValidBet({17}));
    CHECK(Roulette::isValidBet({17, 20}));      // split across
    CHECK(Roulette::isValidBet({17, 18}));      // split down
    CHECK(!Roulette::isValidBet({17, 19}));     // not adjacent
    CHECK(!Roulette::isValidBet({3, 4}));       // different rows of the layout
    CHECK(Roulette::isValidBet({13, 14, 15}));  // street
    CHECK(Roulette::isValidBet({1, 2, 4, 5}));  // corner
    CHECK(!Roulette::isValidBet({2, 3, 5, 6, 7}));
    CHECK(Roulette::isValidBet({0, 1, 2, 3}));
    CHECK(Roulette::isValidBet({3, 2, 1, 6, 5, 4}));  // order does not matter
    CHECK(!Roulette::isValidBet({}));
    CHECK(!Roulette::isValidBet({37}));
    std::vector<int> red;
    for (int n = 1; n <= 36; ++n)
        if (Roulette::isRed(n)) red.push_back(n);
    CHECK(red.size() == 18 && Roulette::isValidBet(red));
}

void testRoulettePayouts() {
    Roulette r(100000, 1);
    // $10 straight on 17, $10 on red, $10 on column 2 (2,5,...,35), $10 on the corner 16-17-19-20.
    std::vector<int> column;
    for (int n = 2; n <= 35; n += 3) column.push_back(n);
    const RouletteSpin& s = r.spin({{{17}, 1000}, {{1, 3, 5, 7, 9, 12, 14, 16, 18, 19, 21, 23, 25, 27, 30, 32, 34, 36}, 1000},
                                    {column, 1000}, {{16, 17, 19, 20}, 1000}},
                                   17);
    CHECK(s.number == 17);
    CHECK(s.staked == 4000);
    // 17 is black: straight pays 36x, column 3x, corner 9x, red loses.
    CHECK(s.returned == 36000 + 0 + 3000 + 9000);
    CHECK(r.bankroll() == 100000 - 4000 + s.returned);
    CHECK(r.stats().spins == 1 && r.history().size() == 1 && r.counts()[17] == 1);

    Roulette zero(100000, 1);
    const RouletteSpin& z = zero.spin({{{0}, 100}, {{2, 4, 6, 8, 10, 12, 14, 16, 18, 20, 22, 24, 26, 28, 30, 32, 34, 36}, 500}}, 0);
    CHECK(z.returned == 3600);  // zero beats the even-money bet
}

void testRouletteRejectsBadBets() {
    Roulette r(5000, 1);
    auto fails = [&](std::vector<RouletteBet> bets) {
        try { r.spin(std::move(bets)); } catch (const GameError&) { return true; }
        return false;
    };
    CHECK(fails({}));
    CHECK(fails({{{17, 19}, 100}}));
    CHECK(fails({{{17}, 50}}));
    CHECK(fails({{{17}, 10'000'000}}));
    CHECK(fails({{{1}, 3000}, {{2}, 3000}}));  // more than the bankroll
    CHECK(r.bankroll() == 5000);               // nothing was taken
}

void testRouletteFairness() {
    Roulette r(1'000'000'000, 99);
    int zeros = 0;
    const int spins = 37000;
    for (int i = 0; i < spins; ++i) zeros += r.spin({{{5}, 100}}).number == 0 ? 1 : 0;
    CHECK(zeros > 800 && zeros < 1200);  // expect 1000
}

// ------------------------------------------------------------------- poker

HandScore score(std::initializer_list<std::pair<int, Suit>> cards) {
    std::vector<Card> v;
    for (auto& c : cards) v.push_back(Card{c.first, c.second});
    return bestOf(v);
}

void testPokerEvaluator() {
    const Suit S = Suit::Spades, H = Suit::Hearts, D = Suit::Diamonds, C = Suit::Clubs;
    HandScore royal = score({{1, S}, {13, S}, {12, S}, {11, S}, {10, S}, {2, H}, {3, D}});
    HandScore straightFlush = score({{9, H}, {8, H}, {7, H}, {6, H}, {5, H}, {1, S}, {1, D}});
    HandScore quads = score({{9, S}, {9, H}, {9, D}, {9, C}, {13, S}, {2, H}, {3, D}});
    HandScore fullHouse = score({{9, S}, {9, H}, {9, D}, {4, C}, {4, S}, {2, H}, {3, D}});
    HandScore flush = score({{2, S}, {7, S}, {9, S}, {11, S}, {13, S}, {4, H}, {4, D}});
    HandScore straight = score({{5, S}, {6, H}, {7, D}, {8, C}, {9, S}, {13, H}, {13, D}});
    HandScore wheel = score({{1, S}, {2, H}, {3, D}, {4, C}, {5, S}, {9, H}, {13, D}});
    HandScore trips = score({{9, S}, {9, H}, {9, D}, {4, C}, {6, S}, {2, H}, {13, D}});
    HandScore twoPair = score({{9, S}, {9, H}, {4, D}, {4, C}, {6, S}, {2, H}, {13, D}});
    HandScore pair = score({{9, S}, {9, H}, {4, D}, {7, C}, {6, S}, {2, H}, {13, D}});
    HandScore high = score({{1, S}, {9, H}, {4, D}, {7, C}, {6, S}, {2, H}, {13, D}});

    CHECK(royal > straightFlush && straightFlush > quads && quads > fullHouse && fullHouse > flush);
    CHECK(flush > straight && straight > trips && trips > twoPair && twoPair > pair && pair > high);
    CHECK(handName(royal) == "Royal Flush" && handName(straightFlush) == "Straight Flush");
    CHECK(handName(wheel) == "Straight");
    CHECK(wheel < straight);  // the wheel is the lowest straight
    CHECK(handName(high) == "High Card");

    // Kickers decide equal pairs; identical boards split.
    HandScore kingKicker = score({{9, S}, {9, H}, {13, D}, {7, C}, {6, S}, {2, H}, {3, D}});
    HandScore tenKicker = score({{9, D}, {9, C}, {10, D}, {7, H}, {6, H}, {2, S}, {3, C}});
    CHECK(kingKicker > tenKicker);
    CHECK(score({{1, S}, {1, H}, {5, D}, {6, C}, {9, S}, {2, H}, {3, D}}) ==
          score({{1, D}, {1, C}, {5, D}, {6, C}, {9, S}, {2, H}, {3, D}}));
}

void testPokerEquity() {
    std::mt19937_64 rng(7);
    const Card aces[2] = {C(1), C(1, Suit::Hearts)};
    const Card junk[2] = {C(7), C(2, Suit::Hearts)};
    double a = estimateEquity(aces, {}, 1, 3000, rng);
    double j = estimateEquity(junk, {}, 1, 3000, rng);
    CHECK(a > 0.82 && a < 0.88);  // AA vs a random hand is about 85%
    CHECK(j > 0.30 && j < 0.40);
}

// Seats: 0 = human, 1.. = bots. Deal order starts left of the button (seat 0 on hand one).
Poker riggedPoker(int bots, std::vector<int> ranksInDealOrder) {
    Poker p(bots, 1000, 5);
    std::vector<Card> order;
    for (int r : ranksInDealOrder) order.push_back(C(r));
    p.deck().rig(order);
    p.setRigged(true);
    return p;
}

void testPokerSidePots() {
    // 3 players. Button seat 0, SB seat 1, BB seat 2, seat 0 acts first.
    // Hole cards (dealt 1, 2, 0 twice): seat0 = A A (best), seat1 = K K, seat2 = Q Q.
    Poker p(2, 1000, 5);
    std::vector<Card> order = {C(13, Suit::Spades), C(12, Suit::Spades), C(1, Suit::Spades),
                               C(13, Suit::Hearts), C(12, Suit::Hearts), C(1, Suit::Hearts),
                               C(2, Suit::Diamonds), C(7, Suit::Clubs), C(9, Suit::Diamonds),
                               C(4, Suit::Clubs), C(3, Suit::Hearts)};
    p.deck().rig(order);
    p.setRigged(true);
    p.seat(0).stack = 200;
    p.deal();
    CHECK(p.toAct() == 0 && p.currentBet() == p.bigBlind());

    p.applyAction(0, PokerAction::Raise, 200);   // short stack shoves
    p.applyAction(1, PokerAction::Raise, 600);
    p.applyAction(2, PokerAction::Call);
    CHECK(p.phase() == PokerPhase::Flop);
    p.applyAction(1, PokerAction::Check);
    p.applyAction(2, PokerAction::Check);
    p.applyAction(1, PokerAction::Check);
    p.applyAction(2, PokerAction::Check);
    p.applyAction(1, PokerAction::Check);
    p.applyAction(2, PokerAction::Check);
    CHECK(p.phase() == PokerPhase::Showdown);
    CHECK(p.pots().size() == 2);
    CHECK(p.pots()[0].amount == 600 && p.pots()[1].amount == 800);
    CHECK(p.seats()[0].stack == 600);   // aces win the main pot only
    CHECK(p.seats()[1].stack == 1200);  // kings win the side pot
    CHECK(p.seats()[2].stack == 400);
}

void testPokerFoldAndErrors() {
    Poker p = riggedPoker(1, {13, 2, 12, 3, 7, 8, 9, 4, 5});
    p.deal();  // heads-up: human is the dealer/small blind and acts first
    CHECK(p.toAct() == 0 && p.seats()[0].bet == 5 && p.seats()[1].bet == 10);
    bool threw = false;
    try { p.applyAction(1, PokerAction::Check); } catch (const GameError&) { threw = true; }
    CHECK(threw);  // not seat 1's turn
    threw = false;
    try { p.act(PokerAction::Check); } catch (const GameError&) { threw = true; }
    CHECK(threw);  // cannot check facing the big blind
    threw = false;
    try { p.act(PokerAction::Raise, 12); } catch (const GameError&) { threw = true; }
    CHECK(threw);  // below the minimum raise
    p.act(PokerAction::Fold);
    CHECK(p.phase() == PokerPhase::Showdown);
    CHECK(p.seats()[0].stack == 995 && p.seats()[1].stack == 1005);
}

// Plays many hands with random human actions against the bots and checks the books.
void testPokerFuzz() {
    for (std::uint64_t seed = 1; seed <= 6; ++seed) {
        Poker p(1 + static_cast<int>(seed % 4), 1000, seed);
        std::mt19937_64 rng(seed * 31);
        long long total = 0;
        for (const PokerSeat& s : p.seats()) total += s.stack;

        bool ok = true;
        for (int hand = 0; hand < 60 && !p.gameOver() && ok; ++hand) {
            p.deal();
            for (int guard = 0; p.handInProgress(); ++guard) {
                if (guard > 400) { ok = false; break; }
                if (p.botTurn()) { p.botStep(); continue; }
                const PokerSeat& me = p.seats()[0];
                const Money toCall = p.currentBet() - me.bet;
                const int roll = static_cast<int>(rng() % 10);
                if (roll < 2 && toCall > 0) p.act(PokerAction::Fold);
                else if (toCall == 0 && roll < 6) p.act(PokerAction::Check);
                else if (toCall > 0 && roll < 8) p.act(PokerAction::Call);
                else if (me.bet + me.stack > p.currentBet()) p.act(PokerAction::Raise, p.currentBet() + p.minRaise() + static_cast<Money>(rng() % 200));
                else p.act(toCall > 0 ? PokerAction::Call : PokerAction::Check);
            }
            long long now = 0;
            for (const PokerSeat& s : p.seats()) {
                now += s.stack;
                if (s.stack < 0) ok = false;
            }
            if (now != total) ok = false;
        }
        CHECK(ok);
    }
}

void testPokerGameOver() {
    Poker p(1, 1000, 3);
    p.seat(0).stack = 10;
    p.seat(1).stack = 1990;
    CHECK(!p.gameOver());
    p.seat(0).stack = 0;
    CHECK(p.gameOver() && !p.humanWonGame());
    bool threw = false;
    try { p.deal(); } catch (const GameError&) { threw = true; }
    CHECK(threw);
}

}  // namespace

int main() {
    testHands();
    testBlackjackPayout();
    testSixToFive();
    testInsurance();
    testBustAndSettlement();
    testSplitAndDouble();
    testSplitAcesGetOneCard();
    testSurrender();
    testDealerSoft17();
    testBetValidation();
    testStrategy();
    testCounting();
    testSimulationHouseEdge();
    testJson();
    testRouletteBetValidation();
    testRoulettePayouts();
    testRouletteRejectsBadBets();
    testRouletteFairness();
    testPokerEvaluator();
    testPokerEquity();
    testPokerSidePots();
    testPokerFoldAndErrors();
    testPokerFuzz();
    testPokerGameOver();

    std::cout << (checks - failures) << "/" << checks << " checks passed\n";
    return failures == 0 ? 0 : 1;
}
