#include "muse/match.hpp"

#include "muse/rules.hpp"

#include <cstdlib>
#include <iostream>
#include <set>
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

    check(summary.games.size() == 2, "one legacy pair produces two games");
    check(summary.games[0].a_color == Color::white,
          "first legacy game assigns evaluator A to White");
    check(summary.games[1].a_color == Color::black,
          "second legacy game swaps evaluator A to Black");
    check(summary.games[0].position_id == "initial_position" &&
              summary.games[1].position_id == "initial_position",
          "legacy match retains the initial-position control");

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

    const auto suite = default_match_suite();
    check(suite.size() == 16, "default suite contains sixteen positions");
    std::set<std::string> ids;
    std::set<std::string> categories;
    std::vector<Position> parsed_positions;
    for (const auto& item : suite) {
        check(ids.insert(item.id).second, "suite position IDs are unique");
        categories.insert(item.category);
        Position position{};
        check(parse_fen(item.fen, position), "suite FEN parses");
        check(is_position_legal(position), "suite FEN passes structural legality checks");
        GameHistory history(position);
        check(!adjudicate_game(position, history).terminal(),
              "suite position is nonterminal at start");
        for (const auto& previous : parsed_positions) {
            check(previous.pieces != position.pieces ||
                      previous.side_to_move != position.side_to_move ||
                      previous.castling != position.castling ||
                      previous.en_passant_square != position.en_passant_square,
                  "suite contains no duplicate position identities");
        }
        parsed_positions.push_back(position);
    }
    check(categories.size() == 4, "suite covers four position categories");

    const MatchSummary suite_smoke = run_paired_match({
        .pairs = suite.size(),
        .node_limit_per_move = 1,
        .max_plies = 2
    }, suite);
    check(suite_smoke.games.size() == 32,
          "sixteen suite positions produce thirty-two color-swapped games");
    check(suite_smoke.truncated + suite_smoke.draws + suite_smoke.a_wins +
              suite_smoke.b_wins == 32,
          "suite smoke test accounts for every completed or truncated game");
    for (std::size_t pair = 0; pair < suite.size(); ++pair) {
        const auto& white_a = suite_smoke.games[pair * 2];
        const auto& black_a = suite_smoke.games[pair * 2 + 1];
        check(white_a.pair_number == pair + 1 &&
                  black_a.pair_number == pair + 1,
              "both color assignments share one pair number");
        check(white_a.position_id == suite[pair].id &&
                  black_a.position_id == suite[pair].id,
              "both games preserve the suite position ID");
        check(white_a.fen == black_a.fen &&
                  white_a.a_color == Color::white &&
                  black_a.a_color == Color::black,
              "paired games use identical FENs and reverse evaluator colors");
    }

    bool rejected = false;
    try {
        (void)run_paired_match({.pairs = 0});
    } catch (const std::invalid_argument&) {
        rejected = true;
    }
    check(rejected, "invalid match configuration is rejected");

    rejected = false;
    auto duplicate_suite = suite;
    duplicate_suite[1].id = duplicate_suite[0].id;
    try {
        (void)run_paired_match({.pairs = duplicate_suite.size()}, duplicate_suite);
    } catch (const std::invalid_argument&) {
        rejected = true;
    }
    check(rejected, "duplicate suite IDs are rejected");

    rejected = false;
    auto invalid_suite = suite;
    invalid_suite[0].fen = "not a FEN";
    try {
        (void)run_paired_match({.pairs = invalid_suite.size()}, invalid_suite);
    } catch (const std::invalid_argument&) {
        rejected = true;
    }
    check(rejected, "invalid suite FEN is rejected");

    std::cout << "Paired match tests passed\n";
    return EXIT_SUCCESS;
}
