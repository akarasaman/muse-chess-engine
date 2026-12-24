#pragma once

#include "muse/position.hpp"

namespace muse {

using Score = int;

class Evaluator {
public:
    virtual ~Evaluator() = default;
    // Returns centipawns from the perspective of position.side_to_move.
    // Terminal positions are handled by search, not by the evaluator.
    [[nodiscard]] virtual Score evaluate(const Position& position) const = 0;
};

class MaterialEvaluator final : public Evaluator {
public:
    [[nodiscard]] Score evaluate(const Position& position) const override;
};

} // namespace muse
