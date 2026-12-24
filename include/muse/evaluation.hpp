#pragma once

#include "muse/position.hpp"

namespace muse {

using Score = int;

// Static evaluation must stay below every mate score, including at maximum search ply.
inline constexpr Score max_static_evaluation_score = 28872;

class Evaluator {
public:
    virtual ~Evaluator() = default;
    // Returns centipawns from the perspective of position.side_to_move.
    // Search throws std::out_of_range for scores outside +/- max_static_evaluation_score.
    // Terminal positions are handled by search, not by the evaluator.
    [[nodiscard]] virtual Score evaluate(const Position& position) const = 0;
};

class MaterialEvaluator final : public Evaluator {
public:
    [[nodiscard]] Score evaluate(const Position& position) const override;
};

} // namespace muse
