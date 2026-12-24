#include "muse/search.hpp"

#include <algorithm>
#include <cassert>
#include <chrono>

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

struct SearchContext {
    SearchContext(const Evaluator& evaluator_arg, SearchLimits limits_arg)
        : evaluator(evaluator_arg), limits(limits_arg),
          started(std::chrono::steady_clock::now()) {}

    const Evaluator& evaluator;
    SearchLimits limits;
    std::chrono::steady_clock::time_point started;
    std::chrono::steady_clock::time_point deadline;
    bool has_deadline{false};
    std::uint64_t nodes{0};
    bool aborted{false};
    SearchStopReason reason{SearchStopReason::completed};

    void visit_node() {
        if (aborted) return;
        if (limits.node_limit != 0 && nodes >= limits.node_limit) {
            aborted = true;
            reason = SearchStopReason::node_limit;
            return;
        }
        ++nodes;
        if (has_deadline && (nodes == 2 || (nodes & 255U) == 0U) &&
            std::chrono::steady_clock::now() >= deadline) {
            aborted = true;
            reason = SearchStopReason::time_limit;
        }
    }
};

Score negamax(Position& position, SearchContext& context, int depth,
              int ply, Score alpha, Score beta) {
    context.visit_node();
    if (context.aborted) return 0;
    if (ply >= max_search_ply) {
        context.aborted = true;
        context.reason = SearchStopReason::maximum_ply;
        return 0;
    }

    // Terminal detection precedes the horizon evaluation.
    auto moves = generate_legal_moves(position);
    if (moves.empty()) {
        return in_check(position, position.side_to_move) ? -mate_score + ply : 0;
    }
    if (depth <= 0) return context.evaluator.evaluate(position);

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
    SearchContext context{evaluator, limits};

    context.has_deadline = limits.time_limit.count() > 0;
    if (context.has_deadline) context.deadline = context.started + limits.time_limit;

    context.nodes = 1; // Count the root position as a searched node.\n    auto root_moves = generate_legal_moves(position);
    if (root_moves.empty()) {
        result.terminal = true;
        result.score = in_check(position, position.side_to_move) ? -mate_score : 0;
        result.elapsed = std::chrono::duration_cast<std::chrono::milliseconds>(
            std::chrono::steady_clock::now() - context.started);
        result.nodes = 1;
        return result;
    }

    // Deterministic fallback exists even if no complete iteration fits the budget.
    result.best_move = root_moves.front();
    result.score = evaluator.evaluate(position);
    const int max_depth = std::clamp(limits.max_depth, 1, max_search_ply - 1);

    for (int depth = 1; depth <= max_depth; ++depth) {
        const std::uint64_t nodes_before = context.nodes;
        Score alpha = -search_infinity;
        Score best_score = -search_infinity;
        std::optional<Move> iteration_best;

        for (const Move& move : root_moves) {
            MoveGuard guard(position, move);
            if (!guard.active()) continue;
            const Score child = negamax(position, context, depth - 1, 1,
                                        -search_infinity, -alpha);
            if (context.aborted) break;
            const Score score = -child;
            if (!iteration_best || score > best_score) {
                best_score = score;
                iteration_best = move;
            }
            if (score > alpha) alpha = score;
        }

        if (context.aborted) break;
        if (iteration_best) {
            result.best_move = iteration_best;
            result.score = best_score;
            result.completed_depth = depth;
        }
        if (context.nodes == nodes_before) break;
    }

    if (context.aborted) {
        result.stop_reason = context.reason;
    } else {
        result.stop_reason = SearchStopReason::depth_limit;
    }
    result.nodes = context.nodes;
    result.elapsed = std::chrono::duration_cast<std::chrono::milliseconds>(
        std::chrono::steady_clock::now() - context.started);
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
