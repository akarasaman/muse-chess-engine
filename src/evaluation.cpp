#include "muse/evaluation.hpp"
#include "muse/pawn_structure.hpp"

#include <array>
#include <bit>
#include <cstddef>

namespace muse {
namespace {

constexpr std::array<Score, 6> piece_values{100, 320, 330, 500, 900, 0};
constexpr std::array<int, 6> phase_values{0, 1, 1, 2, 4, 0};

Score white_material(const Position& position) noexcept {
    Score score = 0;
    for (std::size_t type = 0; type < piece_values.size(); ++type) {
        const auto white_count = std::popcount(position.pieces[0][type]);
        const auto black_count = std::popcount(position.pieces[1][type]);
        score += (static_cast<Score>(white_count) - static_cast<Score>(black_count)) *
                 piece_values[type];
    }
    return score;
}

} // namespace

int game_phase_units(const Position& position) noexcept {
    int units = 0;
    for (std::size_t color = 0; color < 2; ++color) {
        for (std::size_t type = 0; type < phase_values.size(); ++type) {
            units += std::popcount(position.pieces[color][type]) * phase_values[type];
        }
    }
    return units < max_game_phase_units ? units : max_game_phase_units;
}

EvaluationBreakdown evaluate_breakdown(const Position& position) noexcept {
    EvaluationBreakdown breakdown{};
    breakdown.material = white_material(position);
    breakdown.pawn_structure =
        pawn_structure_score_white(extract_pawn_structure_features(position));
    breakdown.game_phase_units = game_phase_units(position);
    return breakdown;
}

Score MaterialEvaluator::evaluate(const Position& position) const {
    // Keep the hot search path equivalent to the Phase 1 material-only evaluator.
    // The diagnostic breakdown computes game phase separately when explicitly requested.
    const Score white_score = white_material(position);
    return position.side_to_move == Color::white ? white_score : -white_score;
}

Score MaterialPawnEvaluator::evaluate(const Position& position) const {
    const Score white_score = evaluate_breakdown(position).total_white();
    return position.side_to_move == Color::white ? white_score : -white_score;
}

} // namespace muse
