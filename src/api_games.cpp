#include <algorithm>
#include <sstream>

#include "api.hpp"
#include "api_util.hpp"

namespace bj {

namespace {

void writeIntArray(JsonWriter& w, const std::vector<int>& values) {
    w.beginArray();
    for (int v : values) w.value(v);
    w.endArray();
}

// "17:500;1,2,4,5:200" -> bets on {17} for 500 and on {1,2,4,5} for 200 (amounts in cents).
std::vector<RouletteBet> parseBets(const std::string& text) {
    std::vector<RouletteBet> bets;
    std::stringstream spots(text);
    std::string spot;
    try {
        while (std::getline(spots, spot, ';')) {
            if (spot.empty()) continue;
            const std::size_t colon = spot.rfind(':');
            if (colon == std::string::npos) throw GameError("Malformed bet");
            RouletteBet bet;
            bet.amount = std::stoll(spot.substr(colon + 1));
            std::stringstream numbers(spot.substr(0, colon));
            std::string number;
            while (std::getline(numbers, number, ',')) bet.numbers.push_back(std::stoi(number));
            bets.push_back(std::move(bet));
        }
    } catch (const GameError&) {
        throw;
    } catch (const std::exception&) {
        throw GameError("Malformed bet");
    }
    return bets;
}

}  // namespace

// ---------------------------------------------------------------- roulette

void Api::rouletteSpin(const Request& req) { roulette_.spin(parseBets(stringParam(req, "bets"))); }

std::string Api::rouletteJson() const {
    const Roulette& r = roulette_;
    JsonWriter w;
    w.beginObject();
    w.field("bankroll", r.bankroll()).field("minBet", Roulette::kMinBet).field("maxBet", Roulette::kMaxBet);

    w.key("wheel");
    writeIntArray(w, std::vector<int>(Roulette::wheelOrder().begin(), Roulette::wheelOrder().end()));
    w.key("reds").beginArray();
    for (int n = 1; n <= 36; ++n)
        if (Roulette::isRed(n)) w.value(n);
    w.endArray();

    w.key("history");
    writeIntArray(w, r.history());
    w.key("counts");
    writeIntArray(w, std::vector<int>(r.counts().begin(), r.counts().end()));

    const RouletteStats& s = r.stats();
    w.key("stats").beginObject();
    w.field("spins", s.spins).field("wagered", s.wagered).field("net", s.net).field("biggestWin", s.biggestWin);
    w.field("reds", s.reds).field("blacks", s.blacks).field("greens", s.greens);
    w.endObject();

    const RouletteSpin& last = r.last();
    w.key("last").beginObject();
    w.field("id", last.id).field("number", last.number);
    w.field("staked", last.staked).field("returned", last.returned).field("net", last.net());
    w.key("bets").beginArray();
    for (const RouletteBetResult& b : last.bets) {
        w.beginObject().key("numbers");
        writeIntArray(w, b.numbers);
        w.field("amount", b.amount).field("won", b.won).field("returned", b.returned).endObject();
    }
    w.endArray();
    w.endObject();

    w.endObject();
    return w.str();
}

// ------------------------------------------------------------------- poker

void Api::pokerAction(const Request& req) {
    const std::string type = stringParam(req, "type");
    const Money amount = intParam(req, "amount", 0);
    if (type == "fold") poker_.act(PokerAction::Fold);
    else if (type == "check") poker_.act(PokerAction::Check);
    else if (type == "call") poker_.act(PokerAction::Call);
    else if (type == "raise") poker_.act(PokerAction::Raise, amount);
    else throw GameError("Unknown poker action");
}

std::string Api::pokerJson() const {
    const Poker& p = poker_;
    const std::vector<PokerSeat>& seats = p.seats();
    const PokerSeat& me = seats[0];
    const bool showdown = p.phase() == PokerPhase::Showdown;

    JsonWriter w;
    w.beginObject();
    w.field("phase", pokerPhaseName(p.phase())).field("hand", p.handNumber());
    w.field("pot", p.totalPot()).field("currentBet", p.currentBet());
    w.field("smallBlind", p.smallBlind()).field("bigBlind", p.bigBlind()).field("startStack", p.startStack());
    w.field("button", p.button()).field("sbSeat", p.smallBlindSeat()).field("bbSeat", p.bigBlindSeat());
    w.field("toAct", p.toAct()).field("humanTurn", p.humanTurn());
    w.field("gameOver", p.gameOver()).field("humanWonGame", p.humanWonGame());

    w.key("board").beginArray();
    for (const Card& c : p.board()) writeCard(w, c);
    w.endArray();

    w.key("seats").beginArray();
    for (int i = 0; i < static_cast<int>(seats.size()); ++i) {
        const PokerSeat& s = seats[static_cast<std::size_t>(i)];
        w.beginObject();
        w.field("name", s.name).field("human", s.human).field("stack", s.stack).field("bet", s.bet);
        w.field("folded", s.folded).field("allIn", s.allIn).field("out", s.out);
        w.field("dealer", i == p.button()).field("lastAction", s.lastAction).field("won", s.won);
        w.field("revealed", s.revealed);
        w.key("cards");
        if (s.dealt && (s.human || s.revealed)) {
            w.beginArray();
            writeCard(w, s.hole[0]);
            writeCard(w, s.hole[1]);
            w.endArray();
        } else if (s.dealt && !s.folded) {
            w.beginArray();
            w.beginObject().field("hidden", true).endObject();
            w.beginObject().field("hidden", true).endObject();
            w.endArray();
        } else {
            w.null();
        }
        w.key("hand");
        if (s.revealed) w.value(handName(s.score));
        else w.null();
        w.endObject();
    }
    w.endArray();

    // What the human may do right now.
    w.key("actions");
    if (p.humanTurn()) {
        const Money toCall = p.currentBet() - me.bet;
        w.beginObject();
        w.field("check", toCall <= 0).field("call", std::min(std::max<Money>(toCall, 0), me.stack));
        w.field("canRaise", me.bet + me.stack > p.currentBet());
        w.field("minRaise", std::min(p.currentBet() + p.minRaise(), me.bet + me.stack));
        w.field("maxRaise", me.bet + me.stack);
        w.field("raiseLabel", p.currentBet() == 0 ? "Bet" : "Raise to");
        w.endObject();
    } else {
        w.null();
    }

    // Win probability against random hands: seeded per street so the number does not jitter.
    w.key("equity");
    if (p.handInProgress() && me.dealt && !me.folded) {
        std::mt19937_64 rng(static_cast<std::uint64_t>(p.handNumber()) * 7919ULL + p.board().size());
        w.value(estimateEquity(me.hole, p.board(), p.countInHand() - 1, 800, rng));
    } else {
        w.null();
    }

    w.key("handName");
    if (me.dealt && !me.folded && p.board().size() >= 3) {
        std::vector<Card> cards(p.board());
        cards.push_back(me.hole[0]);
        cards.push_back(me.hole[1]);
        w.value(handName(bestOf(cards)));
    } else {
        w.null();
    }

    w.key("pots").beginArray();
    if (showdown) {
        for (const PokerPot& pot : p.pots()) {
            w.beginObject().field("amount", pot.amount).key("winners");
            writeIntArray(w, pot.winners);
            w.key("eligible");
            writeIntArray(w, pot.eligible);
            w.endObject();
        }
    }
    w.endArray();
    w.field("humanNet", showdown ? me.won - me.committed : 0LL);

    const PokerStats& st = p.stats();
    w.key("stats").beginObject();
    w.field("hands", st.hands).field("handsWon", st.handsWon).field("biggestWin", st.biggestWin);
    w.field("bestHand", st.bestHand);
    w.endObject();

    const std::vector<std::string>& log = p.log();
    const std::size_t from = log.size() > 40 ? log.size() - 40 : 0;
    w.key("log").beginArray();
    for (std::size_t i = from; i < log.size(); ++i) w.value(log[i]);
    w.endArray();
    w.field("logCount", p.logCount());

    w.endObject();
    return w.str();
}

}  // namespace bj
