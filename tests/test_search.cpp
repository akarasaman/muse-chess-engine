#include "muse/search.hpp"

#include <cstdlib>
#include <iostream>

namespace {
void check(bool condition, const char* message) {
    if (!condition) {
        std::cerr << "FAIL: " << message << '\\n';
        std::exit(EXIT_FAILURE);
    }
}
class ZeroEvaluator final : public muse::Evaluator {
public:
    muse::Score evaluate(const muse::Position&) const override { return 0; }
};
}

int main() {
    ZeroEvaluator zero;
    auto start = muse::starting_position();
    const auto original = start;
    const auto result = muse::search(start, zero, {.max_depth=3});
    check(result.best_move.has_value(), "nonterminal root returns a move");
    check(result.completed_depth == 3, "iterative deepening completes requested depth");
    check(result.score == 0, "zero evaluator returns zero score");
    check(start == original, "search restores the exact root position");

    auto limited = muse::starting_position();
    const auto limited_original = limited;
    const auto stopped = muse::search(limited, zero, {.max_depth=8, .node_limit=1});
    check(stopped.best_move.has_value(), "node interruption retains legal fallback");
    check(stopped.completed_depth == 0, "interrupted first iteration is not published");
    check(stopped.stop_reason == muse::SearchStopReason::node_limit, "node limit is reported");
    check(stopped.nodes == 1, "node limit is respected");
    check(limited == limited_original, "node interruption restores exact root position");

    muse::Position mate;
    check(muse::parse_fen("7k/6Q1/5K2/8/8/8/8/8 b - - 0 1", mate), "mate FEN parses");
    const auto mate_result = muse::search(mate, zero, {.max_depth=4});
    check(mate_result.terminal && !mate_result.best_move, "checkmate root is explicit terminal");
    check(mate_result.score == -muse::mate_score, "checkmate root receives negative mate score");

    muse::Position stale;
    check(muse::parse_fen("7k/5Q2/5K2/8/8/8/8/8 b - - 0 1", stale), "stalemate FEN parses");
    const auto stale_result = muse::search(stale, zero, {.max_depth=4});
    check(stale_result.terminal && !stale_result.best_move, "stalemate root is explicit terminal");
    check(stale_result.score == 0, "stalemate is a draw");

    muse::Position horizon_mate;
    check(muse::parse_fen("7k/6Q1/5K2/8/8/8/8/8 w - - 0 1", horizon_mate), "mate-in-one FEN parses");
    const auto mate_in_one = muse::search(horizon_mate, zero, {.max_depth=1});
    check(mate_in_one.best_move.has_value(), "mate-in-one position returns a move");
    check(mate_in_one.score >= muse::mate_score - 2, "terminal child is detected at depth horizon");

    std::cout << "Search tests passed\\n";
    return EXIT_SUCCESS;
}
