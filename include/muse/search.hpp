#pragma once

#include "muse/evaluation.hpp"
#include "muse/rules.hpp"

#include <chrono>
#include <cstdint>
#include <optional>

namespace muse {

inline constexpr Score mate_score = 29000;
inline constexpr Score search_infinity = 32000;
inline constexpr int max_search_ply = 128;

enum class SearchStopReason {
    completed,
    depth_limit,
    node_limit,
    time_limit,
    maximum_ply
};

struct SearchLimits {
    int max_depth{8};
    std::uint64_t node_limit{0}; // zero means unlimited
    std::chrono::milliseconds time_limit{0}; // zero means unlimited
};

struct SearchResult {
    std::optional<Move> best_move;
    Score score{0};
    int completed_depth{0};
    std::uint64_t nodes{0};
    std::chrono::milliseconds elapsed{0};
    SearchStopReason stop_reason{SearchStopReason::completed};
    bool terminal{false};
};

[[nodiscard]] SearchResult search(Position& position,
                                  const Evaluator& evaluator,
                                  const SearchLimits& limits);

[[nodiscard]] const char* to_string(SearchStopReason reason) noexcept;

} // namespace muse
