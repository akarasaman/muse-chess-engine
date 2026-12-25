#include "muse/evaluation.hpp"

#include <array>
#include <bit>

namespace muse {

Score MaterialEvaluator::evaluate(const Position& position) const {
    constexpr std::array<Score, 6> values{100, 320, 330, 500, 900, 0};
    Score white_score = 0;
    for (std::size_t type = 0; type < values.size(); ++type) {
        const auto white_count = std::popcount(position.pieces[0][type]);
        const auto black_count = std::popcount(position.pieces[1][type]);
        white_score += (static_cast<Score>(white_count) - static_cast<Score>(black_count)) * values[type];
    }
    return position.side_to_move == Color::white ? white_score : -white_score;
}

} // namespace muse
