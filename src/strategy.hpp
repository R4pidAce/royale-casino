#pragma once

#include <string>

#include "hand.hpp"
#include "rules.hpp"

namespace bj {

enum class Action { Hit, Stand, Double, Split, Surrender };

const char* actionName(Action a);

struct Advice {
    Action action;
    std::string reason;
};

struct Options {
    bool canDouble = false;
    bool canSplit = false;
    bool canSurrender = false;
};

// Multi-deck basic strategy. Only recommends actions allowed by `opts`.
Advice advise(const Hand& hand, const Card& dealerUp, const Options& opts, const Rules& rules);

}  // namespace bj
