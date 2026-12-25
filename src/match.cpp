#include "muse/match.hpp"

#include "muse/evaluation.hpp"

#include <stdexcept>

namespace muse {
namespace {

MatchGameResult play_game(std::size_t pair_number, Color a_color,
                          const MatchConfig& config,
                          const Evaluator& evaluator_a,
                          const Evaluator& evaluator_b) {
    Position position = starting_position();
    GameHistory history(position);
    MatchGameResult result{};
    result.pair_number = pair_number;
    result.a_color = a_color;

    GameAdjudication adjudication = adjudicate_game(position, history);
    while (!adjudication.terminal() && result.plies < config.max_plies) {
        const bool a_to_move = position.side_to_move == a_color;
        const std::size_t evaluator_index = a_to_move ? 0U : 1U;
        const Evaluator& evaluator = a_to_move ? evaluator_a : evaluator_b;
        const SearchResult search_result = search(
            position, evaluator,
            {.max_depth = max_search_ply - 1,
             .node_limit = config.node_limit_per_move});

        auto& stats = result.evaluator_stats[evaluator_index];
        stats.nodes += search_result.nodes;
        ++stats.searches;
        stats.completed_depth_total += static_cast<std::uint64_t>(
            search_result.completed_depth);
        stats.elapsed += search_result.elapsed;

        if (!search_result.best_move) {
            throw std::runtime_error("Search returned no move in a nonterminal match position");
        }

        UndoState undo;
        if (!make_move(position, *search_result.best_move, undo)) {
            throw std::runtime_error("Search returned a move that could not be applied");
        }
        ++result.plies;
        history.record(position);
        adjudication = adjudicate_game(
            position, history, result.plies >= config.max_plies);
    }

    result.adjudication = adjudication;
    if (adjudication.reason == GameEndReason::ply_limit) {
        result.outcome = MatchOutcome::truncated;
    } else if (!adjudication.winner) {
        result.outcome = MatchOutcome::draw;
    } else if (*adjudication.winner == a_color) {
        result.outcome = MatchOutcome::a_win;
    } else {
        result.outcome = MatchOutcome::b_win;
    }
    return result;
}

} // namespace

MatchSummary run_paired_match(const MatchConfig& config) {
    if (config.pairs == 0 || config.pairs > 100 ||
        config.node_limit_per_move == 0 ||
        config.node_limit_per_move > 10'000'000 ||
        config.max_plies == 0 || config.max_plies > 1000) {
        throw std::invalid_argument("Match config is outside supported limits");
    }

    MaterialEvaluator evaluator_a;
    MaterialPawnEvaluator evaluator_b;
    MatchSummary summary;
    summary.games.reserve(config.pairs * 2);

    for (std::size_t pair = 1; pair <= config.pairs; ++pair) {
        // The same starting position is played twice with evaluator colors reversed.
        summary.games.push_back(play_game(pair, Color::white, config,
                                          evaluator_a, evaluator_b));
        summary.games.push_back(play_game(pair, Color::black, config,
                                          evaluator_a, evaluator_b));
    }

    for (const auto& game : summary.games) {
        switch (game.outcome) {
            case MatchOutcome::a_win: ++summary.a_wins; break;
            case MatchOutcome::b_win: ++summary.b_wins; break;
            case MatchOutcome::draw: ++summary.draws; break;
            case MatchOutcome::truncated: ++summary.truncated; break;
        }
    }
    return summary;
}

const char* to_string(MatchOutcome outcome) noexcept {
    switch (outcome) {
        case MatchOutcome::a_win: return "A_win";
        case MatchOutcome::b_win: return "B_win";
        case MatchOutcome::draw: return "draw";
        case MatchOutcome::truncated: return "truncated";
    }
    return "unknown";
}

} // namespace muse
