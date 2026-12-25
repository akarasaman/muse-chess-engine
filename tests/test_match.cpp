#include "muse/match.hpp"

#include <cstdlib>
#include <iostream>
#include <stdexcept>

namespace {

void check(bool condition, const char* message) {
    if (!condition) {
        std::cerr << "FAIL: " << message << '\n';
        std::exit(EXIT_FAILURE);
    }
}

} // namespace

int main() {
    using namespace muse;

    const MatchSummary summary = run_paired_match({
        .pairs = 1,
        .node_limit_per_move = 1,
        .max_plies = 2
    });

    check(summary.games.size() == 2, "one pair produces two games");
    check(summary.games[0].a_color == Color::white,
          "first game assigns evaluator A to White");
    check(summary.games[1].a_color == Color::black,
          "second game swaps evaluator A to Black");

    for (const auto& game : summary.games) {
        check(game.plies == 2, "each test game reaches the configured ply cap");
        check(game.adjudication.reason == GameEndReason::ply_limit,
              "ply cap remains a distinct terminal reason");
        check(game.outcome == MatchOutcome::truncated,
              "ply-capped games are not counted as draws");
        check(game.evaluator_stats[0].searches == 1,
              "evaluator A receives one move in each two-ply game");
        check(game.evaluator_stats[1].searches == 1,
              "evaluator B receives one move in each two-ply game");
        check(game.evaluator_stats[0].nodes == 1 &&
                  game.evaluator_stats[1].nodes == 1,
              "each evaluator obeys the one-node-per-move budget");
    }

    check(summary.a_wins == 0 && summary.b_wins == 0 && summary.draws == 0,
          "truncated games are excluded from decisive and draw totals");
    check(summary.truncated == 2, "both games are counted as truncated");

    bool rejected = false;
    try {
        (void)run_paired_match({.pairs = 0});
    } catch (const std::invalid_argument&) {
        rejected = true;
    }
    check(rejected, "invalid match configuration is rejected");

    std::cout << "Paired match tests passed\n";
    return EXIT_SUCCESS;
}
