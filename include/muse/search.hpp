#pragma once

#include "muse/evaluation.hpp"
#include "muse/rules.hpp"

#include <chrono>
#include <cstdint>
#include <functional>
#include <optional>
#include <vector>

namespace muse {

inline constexpr Score mate_score = 29000;
inline constexpr Score search_infinity = 32000;
inline constexpr int max_search_ply = 128;

static_assert(max_static_evaluation_score < mate_score - (max_search_ply - 1));

enum class SearchStopReason {
    completed,
    depth_limit,
    node_limit,
    time_limit,
    maximum_ply
};

enum class RootCandidateScoreStatus { exact, upper_bound, incomplete };

struct RootCandidateDiagnostic {
    int depth{0};
    std::size_t move_index{0};
    Move move{};
    Score alpha_before{-search_infinity};
    Score beta{search_infinity};
    Score score{0};
    std::uint64_t nodes{0};
    RootCandidateScoreStatus status{RootCandidateScoreStatus::incomplete};
    bool became_best{false};
};

struct SearchLimits {
    int max_depth{8};
    std::uint64_t node_limit{0}; // zero means unlimited
    std::chrono::milliseconds time_limit{0}; // zero means unlimited
    // Deadline checks follow root move generation/evaluation, then the first child and every 256 nodes.
    // A single move-generation or evaluator call is not preemptible; expiry is observed at the next check.
    // Optional deterministic clock source for tests; empty uses steady_clock::now().
    std::function<std::chrono::steady_clock::time_point()> clock_now{};
    // Experimental: count exact repetition identities across the game history and search path.
    // When enabled, history must contain the root position as its final element.
    bool history_aware_repetition{false};
    // Experimental: extend nominal depth-zero nodes with capture/promotion quiescence.
    bool quiescence_search{false};
    // Experimental QS cap: maximum consecutive tactical plies expanded from non-check nodes.
    // Zero preserves full QS. Check nodes always search every legal evasion and do not consume this cap.
    int quiescence_max_noncheck_plies{0};
    std::vector<Position> repetition_history{};
    // Diagnostic-only: restrict root search to this legal move; recursive search is unchanged.
    std::optional<Move> forced_root_move{};
    std::vector<RootCandidateDiagnostic>* root_candidate_diagnostics{nullptr};
};

struct SearchResult {
    std::optional<Move> best_move;
    Score score{0};
    int completed_depth{0};
    std::uint64_t nodes{0};
    std::uint64_t quiescence_nodes{0};
    std::uint64_t quiescence_cap_hits{0};
    std::chrono::nanoseconds elapsed{0};
    SearchStopReason stop_reason{SearchStopReason::completed};
    bool terminal{false};
};

[[nodiscard]] SearchResult search(Position& position,
                                  const Evaluator& evaluator,
                                  const SearchLimits& limits);

[[nodiscard]] const char* to_string(SearchStopReason reason) noexcept;

} // namespace muse
