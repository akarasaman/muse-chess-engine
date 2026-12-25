#pragma once

#include "muse/position.hpp"

namespace muse {

using Score = int;

// Static evaluation must stay below every mate score, including at maximum search ply.
inline constexpr Score max_static_evaluation_score = 28872;
inline constexpr int max_game_phase_units = 24;

// All score fields use a White-positive convention, independent of side to move.
// Unimplemented feature terms remain zero until their own tested phase is added.
struct EvaluationBreakdown {
    Score material{0};
    Score pawn_structure{0};
    Score piece_activity{0};
    Score king_safety{0};
    int game_phase_units{0};

    [[nodiscard]] constexpr Score total_white() const noexcept {
        return material + pawn_structure + piece_activity + king_safety;
    }
};

[[nodiscard]] EvaluationBreakdown evaluate_breakdown(const Position& position) noexcept;
// Returns the clamped remaining non-pawn material phase in [0, 24].
// Initial position = 24; bare kings = 0. Promotions cannot exceed 24.
[[nodiscard]] int game_phase_units(const Position& position) noexcept;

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

// Experimental combined evaluator. MaterialEvaluator remains the unchanged baseline.
class MaterialPawnEvaluator final : public Evaluator {
public:
    [[nodiscard]] Score evaluate(const Position& position) const override;
};

} // namespace muse
