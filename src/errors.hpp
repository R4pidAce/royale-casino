#pragma once

#include <stdexcept>

namespace bj {

// Thrown when a player attempts an action that the rules do not allow.
class GameError : public std::runtime_error {
public:
    using std::runtime_error::runtime_error;
};

}  // namespace bj
