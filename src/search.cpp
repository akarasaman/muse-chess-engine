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
    std::uint64_t quiescence_nodes{0};
    std::uint64_t quiescence_cap_hits{0};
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

bool is_quiescence_move(const Position& position, const Move& move) noexcept {
    return move.is_promotion || move.is_en_passant ||
           piece_at(position, move.to) != Piece::none;
}

Score quiescence(Position& position, SearchContext& context,
                 int ply, int noncheck_plies, Score alpha, Score beta) {
    context.visit_node();
    if (context.aborted) return 0;
    ++context.quiescence_nodes;
    if (ply >= max_search_ply) {
        context.aborted = true;
        context.reason = SearchStopReason::maximum_ply;
        return 0;
    }

    RepetitionPathGuard repetition_guard(context, position);
    const bool checked = in_check(position, position.side_to_move);
    // Generate every legal move first so mate/stalemate take precedence over
    // repetition and stand-pat. In check, every legal evasion is searched.
    const auto moves = generate_legal_moves(position);
    if (moves.empty()) return checked ? -mate_score + ply : 0;
    if (is_threefold_repetition(position, context)) return 0;

    Score best = -search_infinity;
    if (!checked) {
        best = checked_evaluation(context.evaluator, position);
        if (best >= beta) return best;
        if (best > alpha) alpha = best;
        // The cap applies only at non-check nodes. A checked node always
        // searches every legal evasion, even after the non-check budget is spent.
        if (context.limits.quiescence_max_noncheck_plies > 0 &&
            noncheck_plies >= context.limits.quiescence_max_noncheck_plies) {
            ++context.quiescence_cap_hits;
            return best;
        }
    }

    for (const Move& move : moves) {
        if (!checked && !is_quiescence_move(position, move)) continue;
        MoveGuard guard(position, move);
        if (!guard.active()) continue;
        const int child_noncheck_plies = noncheck_plies + (checked ? 0 : 1);
        const Score child = quiescence(position, context, ply + 1,
                                       child_noncheck_plies, -beta, -alpha);
        if (context.aborted) return 0;
        const Score score = -child;
        if (score > best) best = score;
        if (score > alpha) alpha = score;
        if (alpha >= beta) break;
    }
    return best;
}

Score negamax(Position& position, SearchContext& context, int depth,
              int ply, Score alpha, Score beta) {
    if (depth <= 0 && context.limits.quiescence_search) {
        return quiescence(position, context, ply, 0, alpha, beta);
    }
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
    SearchContext context{evaluator, limits};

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
    result.quiescence_nodes = context.quiescence_nodes;
    result.quiescence_cap_hits = context.quiescence_cap_hits;
        result.elapsed = std::chrono::duration_cast<std::chrono::nanoseconds>(
            context.now() - context.started);
        assert(position == original);
        return result;
    }

    result.score = checked_evaluation(evaluator, position);
    if (context.deadline_expired()) {
        result.stop_reason = context.reason;
        result.nodes = context.nodes;
    result.quiescence_nodes = context.quiescence_nodes;
    result.quiescence_cap_hits = context.quiescence_cap_hits;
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
                if (limits.root_candidate_diagnostics) {
                    limits.root_candidate_diagnostics->push_back({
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
            if (limits.root_candidate_diagnostics) {
                limits.root_candidate_diagnostics->push_back({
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

    if (context.aborted) {
        result.stop_reason = context.reason;
    } else {
        result.stop_reason = SearchStopReason::depth_limit;
    }
    result.nodes = context.nodes;
    result.quiescence_nodes = context.quiescence_nodes;
    result.quiescence_cap_hits = context.quiescence_cap_hits;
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
