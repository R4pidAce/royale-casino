#include "simulator.hpp"

namespace bj {

SimResult simulate(const Rules& rules, long long rounds, std::uint64_t seed) {
    Rules r = rules;
    r.minBet = r.maxBet = 100;
    Game game(r, 1'000'000'000'000LL, seed);

    for (long long i = 0; i < rounds; ++i) {
        game.placeBet(100);
        if (game.phase() == Phase::Insurance) game.takeInsurance(false);
        while (game.phase() == Phase::PlayerTurn) {
            switch (game.advice()->action) {
                case Action::Hit: game.hit(); break;
                case Action::Stand: game.stand(); break;
                case Action::Double: game.doubleDown(); break;
                case Action::Split: game.split(); break;
                case Action::Surrender: game.surrender(); break;
            }
        }
        game.nextRound();
    }

    const Stats& s = game.stats();
    SimResult out;
    out.rounds = s.rounds;
    out.handsWon = s.handsWon;
    out.handsLost = s.handsLost;
    out.handsPushed = s.handsPushed;
    out.blackjacks = s.blackjacks;
    out.wagered = s.wagered;
    out.net = s.net;
    return out;
}

}  // namespace bj
