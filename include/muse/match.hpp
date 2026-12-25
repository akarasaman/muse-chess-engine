#pragma once

#include "muse/game.hpp"
#include "muse/search.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace muse {

struct MatchConfig {
    std::size_t pairs{8};
    std::uint64_t node_limit_per_move{50'000};
    std::size_t max_plies{200};
};

struct EvaluatorMatchStats {
    std::uint64_t nodes{0};
    std::uint64_t searches{0};
    std::uint64_t completed_depth_total{0};
    std::chrono::nanoseconds elapsed{0};
};

enum class MatchOutcome {
    a_win,
    b_win,
    draw,
    truncated
};

struct MatchGameResult {
    std::size_t pair_number{0};
    Color a_color{Color::white};
    GameAdjudication adjudication{};
    MatchOutcome outcome{MatchOutcome::truncated};
    std::size_t plies{0};
    // Index 0 = evaluator A (material), index 1 = evaluator B (material-pawn).
    std::array<EvaluatorMatchStats, 2> evaluator_stats{};
};

struct MatchSummary {
    std::vector<MatchGameResult> games;
    std::size_t a_wins{0};
    std::size_t b_wins{0};
    std::size_t draws{0};
    std::size_t truncated{0};
};

[[nodiscard]] MatchSummary run_paired_match(const MatchConfig& config);
[[nodiscard]] const char* to_string(MatchOutcome outcome) noexcept;

} // namespace muse
