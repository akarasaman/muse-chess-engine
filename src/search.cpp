#include "muse/search.hpp"

#include <algorithm>
#include <cassert>
#include <chrono>
#include <stdexcept>
#include <utility>

namespace muse {
namespace {

class MoveGuard {
public:
    MoveGuard(Position& position, const Move& move) : position_(position) {
        active_ = make_move(position_, move, undo_);
    }
    ~MoveGuard() {
        if (active_) unmake_move(position_, undo_);
    }
    MoveGuard(const MoveGuard&) = delete;
    MoveGuard& operator=(const MoveGuard&) = delete;
    [[nodiscard]] bool active() const noexcept { return active_; }
private:
    Position& position_;
    UndoState undo_{};
    bool active_{false};
};

bool same_repetition_identity(const Position& lhs, const Position& rhs) noexcept {
    return lhs.pieces == rhs.pieces &&
           lhs.side_to_move == rhs.side_to_move &&
           lhs.castling == rhs.castling &&
           lhs.en_passant_square == rhs.en_passant_square;
}

bool same_move(const Move& lhs, const Move& rhs) noexcept {
    return lhs.from == rhs.from && lhs.to == rhs.to &&
           lhs.is_promotion == rhs.is_promotion && lhs.promotion == rhs.promotion;
}

bool move_creates_third_occurrence(const Position& root, const Move& move,
                                   const std::vector<Position>& history) {
    Position child = root;
    UndoState undo;
    if (!make_move(child, move, undo)) return false;
    std::size_t occurrences = 1;
    for (const Position& previous : history) {
        if (same_repetition_identity(previous, child) && ++occurrences >= 3) return true;
    }
    return false;
}

Score checked_evaluation(const Evaluator& evaluator, const Position& position) {
    const Score score = evaluator.evaluate(position);
    if (score < -max_static_evaluation_score || score > max_static_evaluation_score) {
        throw std::out_of_range("Evaluator score exceeds the permitted static-evaluation range");
    }
    return score;
}

struct SearchContext {
    SearchContext(const Evaluator& evaluator_arg, SearchLimits limits_arg)
        : evaluator(evaluator_arg), limits(std::move(limits_arg)),
          clock_now(limits.clock_now), started(now()) {}

    const Evaluator& evaluator;
    SearchLimits limits;
    std::function<std::chrono::steady_clock::time_point()> clock_now;
    std::chrono::steady_clock::time_point started;
    std::chrono::steady_clock::time_point deadline;
    bool has_deadline{false};
    std::uint64_t nodes{0};
    std::vector<Position> repetition_path;
    bool aborted{false};
    SearchStopReason reason{SearchStopReason::completed};

    [[nodiscard]] std::chrono::steady_clock::time_point now() const {
        return clock_now ? clock_now() : std::chrono::steady_clock::now();
    }

    bool deadline_expired() {
        if (!has_deadline || now() < deadline) return false;
        aborted = true;
        reason = SearchStopReason::time_limit;
        return true;
    }

    void visit_node() {
        if (aborted) return;
        if (limits.node_limit != 0 && nodes >= limits.node_limit) {
            aborted = true;
            reason = SearchStopReason::node_limit;
            return;
        }
        ++nodes;
        if (has_deadline && (nodes == 2 || (nodes & 255U) == 0U)) {
            (void)deadline_expired();
        }
    }
};

class RepetitionPathGuard {
public:
    RepetitionPathGuard(SearchContext& context, const Position& position)
        : context_(context), active_(context.limits.history_aware_repetition) {
        if (active_) context_.repetition_path.push_back(position);
    }
    ~RepetitionPathGuard() {
        if (active_) context_.repetition_path.pop_back();
    }
    RepetitionPathGuard(const RepetitionPathGuard&) = delete;
    RepetitionPathGuard& operator=(const RepetitionPathGuard&) = delete;
private:
    SearchContext& context_;
    bool active_;
};

bool is_threefold_repetition(const Position& position,
                             const SearchContext& context) noexcept {
    if (!context.limits.history_aware_repetition) return false;
    std::size_t occurrences = 0;
    for (const Position& previous : context.limits.repetition_history) {
        if (same_repetition_identity(previous, position) && ++occurrences >= 3) return true;
    }
    for (const Position& previous : context.repetition_path) {
        if (same_repetition_identity(previous, position) && ++occurrences >= 3) return true;
    }
    return false;
}

Score negamax(Position& position, SearchContext& context, int depth,
              int ply, Score alpha, Score beta) {
    context.visit_node();
    if (context.aborted) return 0;
    if (ply >= max_search_ply) {
        context.aborted = true;
        context.reason = SearchStopReason::maximum_ply;
        return 0;
    }

    RepetitionPathGuard repetition_guard(context, position);
    // Checkmate/stalemate retain priority over a repetition draw.
    auto moves = generate_legal_moves(position);
    if (moves.empty()) {
        return in_check(position, position.side_to_move) ? -mate_score + ply : 0;
    }
    if (is_threefold_repetition(position, context)) return 0;
    if (depth <= 0) return checked_evaluation(context.evaluator, position);

    Score best = -search_infinity;
    for (const Move& move : moves) {
        MoveGuard guard(position, move);
        if (!guard.active()) continue;
        const Score child = negamax(position, context, depth - 1, ply + 1, -beta, -alpha);
        if (context.aborted) return 0;
        const Score score = -child;
        if (score > best) best = score;
        if (score > alpha) alpha = score;
        if (alpha >= beta) break;
    }
    return best;
}

} // namespace

SearchResult search(Position& position, const Evaluator& evaluator, const SearchLimits& limits) {
    SearchResult result{};
    const Position original = position;
    std::vector<RootCandidateDiagnostic> internal_root_diagnostics;
    std::vector<RootCandidateDiagnostic>* root_diagnostics = limits.root_candidate_diagnostics;
    if (!root_diagnostics && limits.prefer_non_repetition_on_tie) {
        root_diagnostics = &internal_root_diagnostics;
    }
    SearchContext context{evaluator, limits};

    if (limits.prefer_non_repetition_on_tie && !limits.history_aware_repetition) {
        throw std::invalid_argument(
            "Non-repetition tie-break requires history-aware repetition search");
    }

    if (limits.history_aware_repetition) {
        if (limits.repetition_history.empty() ||
            !same_repetition_identity(limits.repetition_history.back(), position)) {
            throw std::invalid_argument(
                "History-aware search requires repetition_history to end at the root position");
        }
    }

    context.has_deadline = limits.time_limit.count() > 0;
    if (context.has_deadline) context.deadline = context.started + limits.time_limit;

    context.nodes = 1; // Count the root position as a searched node.
    auto root_moves = generate_legal_moves(position);
    if (limits.forced_root_move) {
        const Move requested = *limits.forced_root_move;
        const auto found = std::find_if(root_moves.begin(), root_moves.end(),
            [&requested](const Move& candidate) {
                return candidate.from == requested.from && candidate.to == requested.to &&
                       candidate.is_promotion == requested.is_promotion &&
                       candidate.promotion == requested.promotion;
            });
        if (found == root_moves.end()) {
            throw std::invalid_argument("Forced root move is not legal in the root position");
        }
        const Move selected = *found;
        root_moves.assign(1, selected);
    }
    if (root_moves.empty()) {
        result.terminal = true;
        result.score = in_check(position, position.side_to_move) ? -mate_score : 0;
        result.elapsed = std::chrono::duration_cast<std::chrono::nanoseconds>(
            context.now() - context.started);
        result.nodes = 1;
        return result;
    }

    // A legal fallback is retained even when the deadline expires during root setup.
    result.best_move = root_moves.front();
    if (context.deadline_expired()) {
        result.stop_reason = context.reason;
        result.nodes = context.nodes;
        result.elapsed = std::chrono::duration_cast<std::chrono::nanoseconds>(
            context.now() - context.started);
        assert(position == original);
        return result;
    }

    result.score = checked_evaluation(evaluator, position);
    if (context.deadline_expired()) {
        result.stop_reason = context.reason;
        result.nodes = context.nodes;
        result.elapsed = std::chrono::duration_cast<std::chrono::nanoseconds>(
            context.now() - context.started);
        assert(position == original);
        return result;
    }

    const int max_depth = std::clamp(limits.max_depth, 1, max_search_ply - 1);

    for (int depth = 1; depth <= max_depth && !context.aborted; ++depth) {
        const std::uint64_t nodes_before = context.nodes;
        Score alpha = -search_infinity;
        Score best_score = -search_infinity;
        std::optional<Move> iteration_best;

        for (std::size_t move_index = 0; move_index < root_moves.size(); ++move_index) {
            const Move& move = root_moves[move_index];
            const Score alpha_before = alpha;
            const std::uint64_t nodes_before_candidate = context.nodes;
            MoveGuard guard(position, move);
            if (!guard.active()) continue;
            const Score child = negamax(position, context, depth - 1, 1,
                                        -search_infinity, -alpha_before);
            if (context.aborted) {
                if (root_diagnostics) {
                    root_diagnostics->push_back({
                        .depth = depth, .move_index = move_index, .move = move,
                        .alpha_before = alpha_before, .beta = search_infinity,
                        .score = 0, .nodes = context.nodes - nodes_before_candidate,
                        .status = RootCandidateScoreStatus::incomplete,
                        .became_best = false});
                }
                break;
            }
            const Score score = -child;
            const bool became_best = !iteration_best || score > best_score;
            if (became_best) {
                best_score = score;
                iteration_best = move;
            }
            if (score > alpha) alpha = score;
            if (root_diagnostics) {
                root_diagnostics->push_back({
                    .depth = depth, .move_index = move_index, .move = move,
                    .alpha_before = alpha_before, .beta = search_infinity,
                    .score = score, .nodes = context.nodes - nodes_before_candidate,
                    .status = (move_index == 0 || score > alpha_before)
                        ? RootCandidateScoreStatus::exact
                        : RootCandidateScoreStatus::upper_bound,
                    .became_best = became_best});
            }
        }

        if (context.aborted) break;
        if (iteration_best) {
            result.best_move = iteration_best;
            result.score = best_score;
            result.completed_depth = depth;
        }
        if (context.nodes == nodes_before) break;
    }

    if (limits.prefer_non_repetition_on_tie && result.completed_depth > 0 &&
        result.best_move &&
        move_creates_third_occurrence(position, *result.best_move, limits.repetition_history)) {
        result.tie_break_attempted = true;
        result.tie_break_original_move = result.best_move;
        result.tie_break_completed = true;

        // One aggregate auxiliary budget is shared by every full-window candidate re-search.
        // It is separate from the ordinary iterative-deepening node budget.
        SearchLimits tie_limits = limits;
        tie_limits.node_limit = limits.node_limit == 0 ? 50'000 : limits.node_limit;
        tie_limits.root_candidate_diagnostics = nullptr;
        tie_limits.prefer_non_repetition_on_tie = false;
        tie_limits.forced_root_move.reset();
        SearchContext tie_context{evaluator, tie_limits};
        tie_context.has_deadline = tie_limits.time_limit.count() > 0;
        if (tie_context.has_deadline) {
            tie_context.deadline = tie_context.started + tie_limits.time_limit;
        }

        for (const Move& candidate : root_moves) {
            if (tie_context.deadline_expired()) {
                result.tie_break_completed = false;
                break;
            }
            if (same_move(candidate, *result.best_move)) continue;
            if (move_creates_third_occurrence(position, candidate, limits.repetition_history)) {
                continue;
            }

            const auto& diagnostics = root_diagnostics
                ? *root_diagnostics : internal_root_diagnostics;
            const auto diagnostic = std::find_if(
                diagnostics.begin(), diagnostics.end(),
                [&](const RootCandidateDiagnostic& item) {
                    return item.depth == result.completed_depth &&
                           item.status == RootCandidateScoreStatus::upper_bound &&
                           same_move(item.move, candidate);
                });
            if (diagnostic == diagnostics.end()) continue;

            MoveGuard guard(position, candidate);
            if (!guard.active()) continue;
            const Score child = negamax(position, tie_context,
                                        result.completed_depth - 1, 1,
                                        -search_infinity, search_infinity);
            if (tie_context.aborted || tie_context.deadline_expired()) {
                result.tie_break_completed = false;
                break;
            }
            const Score candidate_score = -child;
            ++result.tie_break_candidates_researched;

            const bool original_still_selected =
                result.tie_break_original_move && result.best_move &&
                same_move(*result.best_move, *result.tie_break_original_move);
            if (candidate_score > result.score ||
                (candidate_score == result.score && original_still_selected)) {
                result.best_move = candidate;
                result.score = candidate_score;
            }
        }
        result.tie_break_nodes = tie_context.nodes;
    }

    if (context.aborted) {
        result.stop_reason = context.reason;
    } else {
        result.stop_reason = SearchStopReason::depth_limit;
    }
    result.nodes = context.nodes + result.tie_break_nodes;
    result.elapsed = std::chrono::duration_cast<std::chrono::nanoseconds>(
        context.now() - context.started);
    assert(position == original);
    (void)original;
    return result;
}

const char* to_string(SearchStopReason reason) noexcept {
    switch (reason) {
        case SearchStopReason::completed: return "completed";
        case SearchStopReason::depth_limit: return "depth_limit";
        case SearchStopReason::node_limit: return "node_limit";
        case SearchStopReason::time_limit: return "time_limit";
        case SearchStopReason::maximum_ply: return "maximum_ply";
    }
    return "unknown";
}

} // namespace muse
