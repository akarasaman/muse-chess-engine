#pragma once

#include "muse/game.hpp"
#include "muse/search.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace muse {

struct MatchConfig {
    std::size_t pairs{8};
    std::uint64_t node_limit_per_move{50'000};
    std::size_t max_plies{200};
    // Empty disables auditing and preserves the existing command output.
    // Non-empty paths are opened in append mode and receive JSON Lines records.
    std::string audit_jsonl_path;
    // Separate opt-in diagnostics; requires history-aware search and never feeds back into move choice.
    std::string candidate_audit_jsonl_path;
    // Opt-in root alpha-beta bound trace for selected third-occurrence roots.
    std::string root_candidate_audit_jsonl_path;
    // Opt-in Phase 2E-B search mode; default preserves the baseline.
    bool history_aware_search{false};
    // Default search policy adopted after F4/F5 paired-match audits.
    bool quiescence_search{true};
    // Maximum consecutive non-check tactical expansions; zero selects Full QS.
    int quiescence_max_noncheck_plies{4};
    // Opt-in paired comparison: A uses full QS, B uses bounded QS, both with one evaluator.
    bool paired_qs_comparison{false};
    std::string comparison_evaluator{"material"};
    int bounded_qs_cap{4};
    int search_depth_limit{max_search_ply - 1};
};

struct MatchPosition {
    std::string id;
    std::string category;
    std::string fen;
    std::string split;
    std::uint64_t seed{0};
    std::size_t game_index{0};
    std::size_t source_ply{0};
};

struct EvaluatorMatchStats {
    std::uint64_t nodes{0};
    std::uint64_t quiescence_nodes{0};
    std::uint64_t quiescence_cap_hits{0};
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
    std::string position_id;
    std::string category;
    std::string fen;
    Color a_color{Color::white};
    GameAdjudication adjudication{};
    MatchOutcome outcome{MatchOutcome::truncated};
    std::size_t plies{0};
    std::vector<std::string> moves_uci;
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

// The original pilot: every pair starts from the standard initial position.
[[nodiscard]] MatchSummary run_paired_match(const MatchConfig& config);

// Diverse fixed-FEN experiment. Each supplied position is played twice with
// evaluator colors reversed. Position IDs must be unique and positions must
// be distinct, structurally consistent, and nonterminal.
[[nodiscard]] MatchSummary run_paired_match(
    const MatchConfig& config, const std::vector<MatchPosition>& positions);
[[nodiscard]] std::vector<MatchPosition> default_match_suite();
[[nodiscard]] const char* to_string(MatchOutcome outcome) noexcept;

} // namespace muse
