#include "muse/match.hpp"

#include "muse/evaluation.hpp"

#include <fstream>
#include <memory>
#include <ostream>
#include <sstream>
#include <stdexcept>
#include <string_view>
#include <unordered_set>

namespace muse {
namespace {

constexpr std::size_t kMaxMatchPairs = 512;

struct PreparedPosition {
    MatchPosition metadata;
    Position position;
};

void validate_config(const MatchConfig& config) {
    if (config.pairs == 0 || config.pairs > kMaxMatchPairs ||
        config.node_limit_per_move == 0 ||
        config.node_limit_per_move > 10'000'000 ||
        config.max_plies == 0 || config.max_plies > 1000 ||
        config.quiescence_max_noncheck_plies < 0 ||
        config.quiescence_max_noncheck_plies > 16 ||
        config.search_depth_limit < 1 || config.search_depth_limit >= max_search_ply ||
        (config.paired_qs_comparison &&
         ((config.comparison_evaluator != "material" &&
           config.comparison_evaluator != "material-pawn") ||
          config.bounded_qs_cap < 1 || config.bounded_qs_cap > 16))) {
        throw std::invalid_argument("Match config is outside supported limits");
    }
}

bool same_repetition_identity(const Position& lhs, const Position& rhs) {
    return lhs.pieces == rhs.pieces &&
           lhs.side_to_move == rhs.side_to_move &&
           lhs.castling == rhs.castling &&
           lhs.en_passant_square == rhs.en_passant_square;
}

std::string json_escape(std::string_view value) {
    std::ostringstream out;
    for (const unsigned char ch : value) {
        switch (ch) {
            case '"': out << "\""; break;
            case '\\': out << "\\"; break;
            case '\b': out << "\\b"; break;
            case '\f': out << "\\f"; break;
            case '\n': out << "\n"; break;
            case '\r': out << "\\r"; break;
            case '\t': out << "\\t"; break;
            default:
                if (ch < 0x20) {
                    constexpr char hex[] = "0123456789abcdef";
                    out << "\\u00" << hex[ch >> 4] << hex[ch & 0x0f];
                } else {
                    out << static_cast<char>(ch);
                }
        }
    }
    return out.str();
}

std::string move_to_uci(const Move& move) {
    std::string name;
    name += static_cast<char>('a' + file_of(move.from));
    name += static_cast<char>('1' + rank_of(move.from));
    name += static_cast<char>('a' + file_of(move.to));
    name += static_cast<char>('1' + rank_of(move.to));
    if (move.is_promotion) {
        constexpr char promotion_chars[] = {'p', 'n', 'b', 'r', 'q', 'k'};
        name += promotion_chars[static_cast<std::size_t>(move.promotion)];
    }
    return name;
}

void write_index_array(std::ostream& out, const std::vector<std::size_t>& values) {
    out << '[';
    for (std::size_t i = 0; i < values.size(); ++i) {
        if (i != 0) out << ',';
        out << values[i];
    }
    out << ']';
}

void write_string_array(std::ostream& out, const std::vector<std::string>& values) {
    out << '[';
    for (std::size_t i = 0; i < values.size(); ++i) {
        if (i != 0) out << ',';
        out << "\"" << json_escape(values[i]) << "\"";
    }
    out << ']';
}

void write_fen_array(std::ostream& out, const std::vector<Position>& positions) {
    out << '[';
    for (std::size_t i = 0; i < positions.size(); ++i) {
        if (i != 0) out << ',';
        out << "\"" << json_escape(to_fen(positions[i])) << "\"";
    }
    out << ']';
}

std::string make_game_id(std::size_t pair_number, Color a_color) {
    return "pair_" + std::to_string(pair_number) + "_a_" +
           (a_color == Color::white ? "white" : "black");
}

std::unique_ptr<std::ofstream> open_audit(const std::string& path,
                                            const char* description) {
    if (path.empty()) return {};
    auto output = std::make_unique<std::ofstream>(path, std::ios::out | std::ios::app);
    if (!*output) {
        throw std::runtime_error(std::string("Unable to open ") + description + ": " + path);
    }
    return output;
}

MatchGameResult play_game(std::size_t pair_number,
                          const MatchPosition& metadata,
                          const Position& starting_position,
                          Color a_color,
                          const MatchConfig& config,
                          const Evaluator& evaluator_a,
                          const Evaluator& evaluator_b,
                          std::ostream* audit,
                          std::ostream* candidate_audit,
                          std::ostream* root_candidate_audit) {
    Position position = starting_position;
    GameHistory history(position);
    MatchGameResult result{};
    result.pair_number = pair_number;
    result.position_id = metadata.id;
    result.category = metadata.category;
    result.fen = metadata.fen;
    result.a_color = a_color;

    GameAdjudication adjudication = adjudicate_game(position, history);
    while (!adjudication.terminal() && result.plies < config.max_plies) {
        const bool a_to_move = position.side_to_move == a_color;
        const std::size_t evaluator_index = a_to_move ? 0U : 1U;
        const Evaluator& evaluator = a_to_move ? evaluator_a : evaluator_b;
        const char* evaluator_name = config.paired_qs_comparison
            ? (config.comparison_evaluator == "material"
                ? (a_to_move ? "A/material" : "B/material")
                : (a_to_move ? "A/material-pawn" : "B/material-pawn"))
            : (a_to_move ? "A/material" : "B/material-pawn");
        const std::string before_fen = audit ? to_fen(position) : std::string{};
        std::vector<Move> legal_moves;
        std::vector<std::string> immediate_repeat_moves;
        std::vector<std::string> non_repeating_moves;
        if (audit) {
            legal_moves = generate_legal_moves(position);
            for (const Move& candidate_move : legal_moves) {
                Position candidate = position;
                UndoState candidate_undo;
                if (!make_move(candidate, candidate_move, candidate_undo)) continue;
                if (history.occurrences(candidate) > 0) {
                    immediate_repeat_moves.push_back(move_to_uci(candidate_move));
                } else {
                    non_repeating_moves.push_back(move_to_uci(candidate_move));
                }
            }
        }
        std::vector<RootCandidateDiagnostic> root_diagnostics;
        const SearchResult search_result = search(
            position, evaluator,
            {.max_depth = config.search_depth_limit,
             .node_limit = config.node_limit_per_move,
             .history_aware_repetition = config.history_aware_search,
             .quiescence_search = config.quiescence_search || config.paired_qs_comparison,
             .quiescence_max_noncheck_plies = config.paired_qs_comparison
                 ? (!a_to_move ? config.bounded_qs_cap : 0)
                 : config.quiescence_max_noncheck_plies,
             .repetition_history = config.history_aware_search
                 ? history.positions() : std::vector<Position>{},
             .root_candidate_diagnostics = root_candidate_audit ? &root_diagnostics : nullptr});

        auto& stats = result.evaluator_stats[evaluator_index];
        stats.nodes += search_result.nodes;
        stats.quiescence_nodes += search_result.quiescence_nodes;
        stats.quiescence_cap_hits += search_result.quiescence_cap_hits;
        ++stats.searches;
        stats.completed_depth_total += static_cast<std::uint64_t>(
            search_result.completed_depth);
        stats.elapsed += search_result.elapsed;

        if (!search_result.best_move) {
            throw std::runtime_error("Search returned no move in a nonterminal match position");
        }

        const std::string chosen_move = move_to_uci(*search_result.best_move);
        if (root_candidate_audit && config.history_aware_search) {
            Position selected_position = position;
            UndoState selected_undo;
            if (!make_move(selected_position, *search_result.best_move, selected_undo)) {
                throw std::runtime_error("Unable to inspect selected root move for root-bound audit");
            }
            if (history.occurrences(selected_position) + 1 >= 3) {
                for (const auto& diagnostic : root_diagnostics) {
                    const char* status = diagnostic.status == RootCandidateScoreStatus::exact
                        ? "EXACT" : (diagnostic.status == RootCandidateScoreStatus::upper_bound
                            ? "UPPER_BOUND" : "INCOMPLETE");
                    *root_candidate_audit << "{\"event\":\"root_candidate\""
                        << ",\"game_id\":\"" << make_game_id(pair_number, a_color) << "\""
                        << ",\"position_id\":\"" << json_escape(metadata.id) << "\""
                        << ",\"ply\":" << result.plies + 1
                        << ",\"root_fen\":\"" << json_escape(to_fen(position)) << "\""
                        << ",\"depth\":" << diagnostic.depth
                        << ",\"move_index\":" << diagnostic.move_index
                        << ",\"move\":\"" << move_to_uci(diagnostic.move) << "\""
                        << ",\"alpha_before\":" << diagnostic.alpha_before
                        << ",\"beta\":" << diagnostic.beta
                        << ",\"score\":";
                    if (diagnostic.status == RootCandidateScoreStatus::incomplete) *root_candidate_audit << "null";
                    else *root_candidate_audit << diagnostic.score;
                    *root_candidate_audit << ",\"nodes\":" << diagnostic.nodes
                        << ",\"score_status\":\"" << status << "\""
                        << ",\"became_best\":" << (diagnostic.became_best ? "true" : "false")
                        << "}\n";
                }
                root_candidate_audit->flush();
                if (!*root_candidate_audit) throw std::runtime_error("Failed writing root-candidate diagnostic JSONL");
            }
        }

        if (candidate_audit && config.history_aware_search) {
            Position selected_position = position;
            UndoState selected_undo;
            if (!make_move(selected_position, *search_result.best_move, selected_undo)) {
                throw std::runtime_error("Unable to inspect selected root move for candidate audit");
            }
            const bool selected_creates_third =
                history.occurrences(selected_position) + 1 >= 3;
            if (selected_creates_third) {
                const int target_depth = search_result.completed_depth;
                *candidate_audit << "{\"event\":\"candidate_root\","
                    << "\"game_id\":\"" << make_game_id(pair_number, a_color) << "\","
                    << "\"pair_id\":" << pair_number
                    << ",\"position_id\":\"" << json_escape(metadata.id) << "\""
                    << ",\"category\":\"" << json_escape(metadata.category) << "\""
                    << ",\"ply\":" << result.plies + 1
                    << ",\"root_fen\":\"" << json_escape(to_fen(position)) << "\""
                    << ",\"side_to_move\":\""
                    << (position.side_to_move == Color::white ? "white" : "black") << "\""
                    << ",\"evaluator\":\"" << evaluator_name << "\""
                    << ",\"selected_move\":\"" << chosen_move << "\""
                    << ",\"root_score\":" << search_result.score
                    << ",\"root_completed_depth\":" << search_result.completed_depth
                    << ",\"root_stop_reason\":\"" << to_string(search_result.stop_reason) << "\""
                    << ",\"target_depth\":" << target_depth
                    << ",\"history_fens\":";
                write_fen_array(*candidate_audit, history.positions());
                *candidate_audit << "}\n";

                const auto candidates = generate_legal_moves(position);
                for (const Move& candidate_move : candidates) {
                    Position candidate_position = position;
                    UndoState candidate_undo;
                    if (!make_move(candidate_position, candidate_move, candidate_undo)) {
                        throw std::runtime_error("Generated legal candidate could not be applied");
                    }
                    const bool creates_third =
                        history.occurrences(candidate_position) + 1 >= 3;
                    SearchResult candidate_result{};
                    bool searched = target_depth > 0;
                    std::string diagnostic_error;
                    if (searched) {
                        try {
                            candidate_result = search(
                                position, evaluator,
                                {.max_depth = target_depth,
                                 .node_limit = config.node_limit_per_move,
                                 .history_aware_repetition = true,
                                 .quiescence_search = config.quiescence_search,
                                 .quiescence_max_noncheck_plies = config.quiescence_max_noncheck_plies,
                                 .repetition_history = history.positions(),
                                 .forced_root_move = candidate_move});
                        } catch (const std::exception& error) {
                            searched = false;
                            diagnostic_error = error.what();
                        }
                    }
                    const bool exact = searched &&
                        candidate_result.completed_depth == target_depth &&
                        candidate_result.stop_reason == SearchStopReason::depth_limit;
                    *candidate_audit << "{\"event\":\"candidate_score\","
                        << "\"game_id\":\"" << make_game_id(pair_number, a_color) << "\","
                        << "\"position_id\":\"" << json_escape(metadata.id) << "\""
                        << ",\"ply\":" << result.plies + 1
                        << ",\"candidate_move\":\"" << move_to_uci(candidate_move) << "\""
                        << ",\"creates_third_occurrence\":"
                        << (creates_third ? "true" : "false")
                        << ",\"score_status\":\""
                        << (exact ? "EXACT_FIXED_DEPTH" : (searched ? "INCOMPLETE" : (!diagnostic_error.empty() ? "ERROR" : "UNAVAILABLE_NO_COMPLETED_ROOT_DEPTH")))
                        << "\"";
                    if (searched) {
                        *candidate_audit << ",\"score_root_perspective\":" << candidate_result.score
                            << ",\"completed_depth\":" << candidate_result.completed_depth
                            << ",\"nodes\":" << candidate_result.nodes
                            << ",\"elapsed_ns\":" << candidate_result.elapsed.count()
                            << ",\"stop_reason\":\"" << to_string(candidate_result.stop_reason) << "\"";
                    } else {
                        *candidate_audit << ",\"score_root_perspective\":null"
                            << ",\"completed_depth\":0,\"nodes\":0,\"elapsed_ns\":0"
                            << ",\"stop_reason\":\""
                            << (!diagnostic_error.empty() ? "exception" : "not_run") << "\"";
                        if (!diagnostic_error.empty()) {
                            *candidate_audit << ",\"error\":\""
                                << json_escape(diagnostic_error) << "\"";
                        }
                    }
                    *candidate_audit << "}\n";
                }
                candidate_audit->flush();
                if (!*candidate_audit) {
                    throw std::runtime_error("Failed writing candidate diagnostic JSONL records");
                }
            }
        }
        UndoState undo;
        if (!make_move(position, *search_result.best_move, undo)) {
            throw std::runtime_error("Search returned a move that could not be applied");
        }
        ++result.plies;
        result.moves_uci.push_back(chosen_move);
        history.record(position);
        adjudication = adjudicate_game(
            position, history, result.plies >= config.max_plies);

        if (audit) {
            const auto matching_plies = history.matching_plies(position);
            std::vector<std::size_t> prior_matching_plies = matching_plies;
            if (!prior_matching_plies.empty()) prior_matching_plies.pop_back();
            const bool chosen_repeats = !prior_matching_plies.empty();
            const std::size_t cycle_length = chosen_repeats
                ? result.plies - prior_matching_plies.back() : 0;
            *audit << "{\"event\":\"ply\""
                   << ",\"game_id\":\"" << make_game_id(pair_number, a_color) << "\""
                   << ",\"pair_id\":" << pair_number
                   << ",\"position_id\":\"" << json_escape(metadata.id) << "\""
                   << ",\"category\":\"" << json_escape(metadata.category) << "\""
                   << ",\"split\":\"" << json_escape(metadata.split) << "\""
                   << ",\"source_seed\":" << metadata.seed
                   << ",\"source_game_index\":" << metadata.game_index
                   << ",\"source_ply\":" << metadata.source_ply
                   << ",\"ply\":" << result.plies
                   << ",\"fen_before\":\"" << json_escape(before_fen) << "\""
                   << ",\"side_to_move\":\"" << (a_to_move ? (a_color == Color::white ? "white" : "black")
                                                                    : (a_color == Color::white ? "black" : "white")) << "\""
                   << ",\"evaluator\":\"" << evaluator_name << "\""
                   << ",\"search_mode\":\"" << (config.history_aware_search ? "history_aware" : "baseline") << "\""
                   << ",\"chosen_move\":\"" << chosen_move << "\""
                   << ",\"root_score\":" << search_result.score
                   << ",\"completed_depth\":" << search_result.completed_depth
                   << ",\"nodes\":" << search_result.nodes
                   << ",\"quiescence_nodes\":" << search_result.quiescence_nodes
                   << ",\"quiescence_cap_hits\":" << search_result.quiescence_cap_hits
                   << ",\"quiescence_mode\":\""
                   << (config.paired_qs_comparison
                       ? (a_to_move ? "full" : "bounded_cap")
                       : (config.quiescence_search ? "full" : "off")) << "\""
                   << ",\"quiescence_cap\":"
                   << (config.paired_qs_comparison && !a_to_move ? config.bounded_qs_cap : 0)
                   << ",\"elapsed_ns\":" << search_result.elapsed.count()
                   << ",\"stop_reason\":\"" << to_string(search_result.stop_reason) << "\""
                   << ",\"legal_move_count\":" << legal_moves.size()
                   << ",\"immediate_repeat_moves\":";
            write_string_array(*audit, immediate_repeat_moves);
            *audit << ",\"legal_moves_avoiding_immediate_repeat\":";
            write_string_array(*audit, non_repeating_moves);
            *audit << ",\"fen_after\":\"" << json_escape(to_fen(position)) << "\""
                   << ",\"occurrence_count_after\":" << matching_plies.size()
                   << ",\"prior_matching_plies\":";
            write_index_array(*audit, prior_matching_plies);
            *audit << ",\"chosen_move_repeats_prior_position\":"
                   << (chosen_repeats ? "true" : "false")
                   << ",\"cycle_length\":";
            if (chosen_repeats) *audit << cycle_length;
            else *audit << "null";
            *audit << "}\n";
            audit->flush();
            if (!*audit) throw std::runtime_error("Failed writing audit JSONL ply record");
        }
    }

    result.adjudication = adjudication;
    if (audit) {
        const auto matching_plies = history.matching_plies(position);
        const bool repetition_end = adjudication.reason == GameEndReason::threefold_repetition;
        const char* outcome_name = adjudication.reason == GameEndReason::ply_limit
            ? "truncated" : (!adjudication.winner ? "draw"
                : (*adjudication.winner == a_color ? "A_win" : "B_win"));
        const std::size_t cycle_length = repetition_end && matching_plies.size() >= 2
            ? matching_plies.back() - matching_plies[matching_plies.size() - 2] : 0;
        *audit << "{\"event\":\"game_end\""
               << ",\"game_id\":\"" << make_game_id(pair_number, a_color) << "\""
               << ",\"pair_id\":" << pair_number
               << ",\"position_id\":\"" << json_escape(metadata.id) << "\""
               << ",\"category\":\"" << json_escape(metadata.category) << "\""
               << ",\"split\":\"" << json_escape(metadata.split) << "\""
               << ",\"source_seed\":" << metadata.seed
               << ",\"source_game_index\":" << metadata.game_index
               << ",\"source_ply\":" << metadata.source_ply
               << ",\"a_color\":\"" << (a_color == Color::white ? "white" : "black") << "\""
               << ",\"fen\":\"" << json_escape(metadata.fen) << "\""
               << ",\"evaluator\":\"" << (config.paired_qs_comparison ? config.comparison_evaluator : "legacy_pair") << "\""
               << ",\"a_quiescence_mode\":\"" << (config.paired_qs_comparison ? "full" : (config.quiescence_search ? "full" : "off")) << "\""
               << ",\"b_quiescence_mode\":\"" << (config.paired_qs_comparison ? "bounded_cap" : (config.quiescence_search ? "full" : "off")) << "\""
               << ",\"bounded_qs_cap\":" << (config.paired_qs_comparison ? config.bounded_qs_cap : 0)
               << ",\"search_mode\":\"" << (config.history_aware_search ? "history_aware" : "baseline") << "\""
               << ",\"end_reason\":\"" << to_string(adjudication.reason) << "\""
               << ",\"outcome\":\"" << outcome_name << "\""
               << ",\"plies\":" << result.plies
               << ",\"a_nodes\":" << result.evaluator_stats[0].nodes
               << ",\"a_quiescence_nodes\":" << result.evaluator_stats[0].quiescence_nodes
               << ",\"a_cap_hits\":" << result.evaluator_stats[0].quiescence_cap_hits
               << ",\"a_searches\":" << result.evaluator_stats[0].searches
               << ",\"a_completed_depth_total\":" << result.evaluator_stats[0].completed_depth_total
               << ",\"a_elapsed_ns\":" << result.evaluator_stats[0].elapsed.count()
               << ",\"b_nodes\":" << result.evaluator_stats[1].nodes
               << ",\"b_quiescence_nodes\":" << result.evaluator_stats[1].quiescence_nodes
               << ",\"b_cap_hits\":" << result.evaluator_stats[1].quiescence_cap_hits
               << ",\"b_searches\":" << result.evaluator_stats[1].searches
               << ",\"b_completed_depth_total\":" << result.evaluator_stats[1].completed_depth_total
               << ",\"b_elapsed_ns\":" << result.evaluator_stats[1].elapsed.count()
               << ",\"repeated_position_fen\":";
        if (repetition_end) *audit << "\"" << json_escape(to_fen(position)) << "\"";
        else *audit << "null";
        *audit << ",\"occurrence_plies\":";
        if (repetition_end) write_index_array(*audit, matching_plies);
        else *audit << "[]";
        *audit << ",\"cycle_length\":";
        if (repetition_end) *audit << cycle_length;
        else *audit << "null";
        *audit << "}\n";
        audit->flush();
        if (!*audit) throw std::runtime_error("Failed writing audit JSONL game-end record");
    }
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

void accumulate_summary(MatchSummary& summary) {
    for (const auto& game : summary.games) {
        switch (game.outcome) {
            case MatchOutcome::a_win: ++summary.a_wins; break;
            case MatchOutcome::b_win: ++summary.b_wins; break;
            case MatchOutcome::draw: ++summary.draws; break;
            case MatchOutcome::truncated: ++summary.truncated; break;
        }
    }
}

MatchSummary run_positions(const MatchConfig& config,
                           const std::vector<PreparedPosition>& positions,
                           std::ostream* audit,
                           std::ostream* candidate_audit,
                           std::ostream* root_candidate_audit) {
    MaterialEvaluator evaluator_a;
    MaterialPawnEvaluator evaluator_b;
    const Evaluator* selected_a = &evaluator_a;
    const Evaluator* selected_b = &evaluator_b;
    if (config.paired_qs_comparison) {
        if (config.comparison_evaluator == "material") selected_b = &evaluator_a;
        else selected_a = selected_b = &evaluator_b;
    }
    MatchSummary summary;
    summary.games.reserve(positions.size() * 2);

    for (std::size_t index = 0; index < positions.size(); ++index) {
        const auto& item = positions[index];
        const std::size_t pair_number = index + 1;
        // Both games use the exact same FEN; only evaluator color assignment changes.
        summary.games.push_back(play_game(pair_number, item.metadata, item.position,
                                          Color::white, config, *selected_a, *selected_b, audit, candidate_audit, root_candidate_audit));
        summary.games.push_back(play_game(pair_number, item.metadata, item.position,
                                          Color::black, config, *selected_a, *selected_b, audit, candidate_audit, root_candidate_audit));
    }

    accumulate_summary(summary);
    return summary;
}

} // namespace

std::vector<MatchPosition> default_match_suite() {
    // Fixed, hand-curated positions. These are experimental test positions,
    // not a statistically sampled or historically verified game database.
    return {
        {"opening_start", "opening", "rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1"},
        {"opening_ruy", "opening", "r1bq1rk1/2p1bppp/p1np1n2/1p2p3/4P3/1B3N2/PPPP1PPP/RNBQR1K1 w - - 0 8"},
        {"opening_qgd", "opening", "rnbqkb1r/ppp2ppp/2n1pn2/3p4/2PP4/2N5/PP2PPPP/R1BQKBNR w KQkq - 4 4"},
        {"opening_sicilian", "opening", "rnbqkb1r/1p2pppp/p2p1n2/8/3NP3/2N5/PPP2PPP/R1BQKB1R w KQkq - 1 6"},

        {"middlegame_01", "middlegame", "r2q1rk1/pp2bppp/2n1bn2/2ppp3/2P1P3/2NP1N2/PP1B1PPP/R1BQ1RK1 w - - 0 10"},
        {"middlegame_02", "middlegame", "r1b2rk1/ppq1bppp/2n1pn2/2pp4/3P4/2P1PN2/PP1NBPPP/R1BQ1RK1 w - - 0 10"},
        {"middlegame_03", "middlegame", "r3r1k1/ppq2ppp/2n1bn2/2bp4/3P4/2NBPN2/PPQ2PPP/R3R1K1 w - - 0 15"},
        {"middlegame_04", "middlegame", "2r2rk1/1bq2ppp/p1n1pn2/1p1p4/3P4/1BN1PN2/PPQ2PPP/2RR2K1 w - - 0 18"},

        {"pawn_structure_01", "pawn_structure", "4k3/pp3ppp/2p5/3pP3/3P4/2P5/PP3PPP/4K3 w - - 0 20"},
        {"pawn_structure_02", "pawn_structure", "4k3/1p3pp1/p1p1p2p/P1PpP3/1P1P4/8/5PPP/4K3 w - - 0 28"},
        {"pawn_structure_03", "pawn_structure", "4k3/pp4p1/2p1p3/3pPp2/3P1P2/2P5/PP4P1/4K3 w - - 0 24"},
        {"pawn_structure_04", "pawn_structure", "4k3/1p3pp1/p1p1p2p/2PpP3/1P1P1P2/8/6PP/4K3 b - - 0 31"},

        {"endgame_01", "endgame", "8/5k2/6p1/4p3/4P3/6P1/5K2/8 w - - 0 40"},
        {"endgame_02", "endgame", "8/8/4k3/3p4/3P4/4K3/8/8 b - - 0 50"},
        {"endgame_03", "endgame", "8/8/2k5/8/2p5/2K5/8/8 w - - 0 60"},
        {"endgame_04", "endgame", "8/8/2k5/8/3p4/3K4/8/3R4 w - - 0 45"}
    };
}

MatchSummary run_paired_match(const MatchConfig& config) {
    validate_config(config);
    const MatchPosition initial{
        "initial_position", "control",
        "rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1"
    };
    Position position = starting_position();
    const std::vector<PreparedPosition> positions(
        config.pairs, PreparedPosition{initial, position});
    if (!config.candidate_audit_jsonl_path.empty() && !config.history_aware_search) {
        throw std::invalid_argument("Candidate audit requires --history-aware-search");
    }
    auto audit = open_audit(config.audit_jsonl_path, "audit JSONL path");
    auto candidate_audit = open_audit(config.candidate_audit_jsonl_path, "candidate audit JSONL path");
    auto root_candidate_audit = open_audit(config.root_candidate_audit_jsonl_path, "root candidate audit JSONL path");
    if (!config.root_candidate_audit_jsonl_path.empty() && !config.history_aware_search) {
        throw std::invalid_argument("Root candidate audit requires --history-aware-search");
    }
    return run_positions(config, positions, audit.get(), candidate_audit.get(), root_candidate_audit.get());
}

MatchSummary run_paired_match(
    const MatchConfig& config, const std::vector<MatchPosition>& positions) {
    validate_config(config);
    if (positions.empty() || positions.size() > kMaxMatchPairs ||
        config.pairs != positions.size()) {
        throw std::invalid_argument(
            "Diverse match config pairs must equal the non-empty position count (maximum 512)");
    }

    std::unordered_set<std::string> ids;
    std::vector<PreparedPosition> prepared;
    prepared.reserve(positions.size());

    for (const auto& metadata : positions) {
        if (metadata.id.empty() || metadata.category.empty() ||
            !ids.insert(metadata.id).second) {
            throw std::invalid_argument("Match position IDs/categories must be non-empty and IDs unique");
        }

        Position position{};
        if (!parse_fen(metadata.fen, position) || !is_position_legal(position)) {
            throw std::invalid_argument("Invalid or structurally inconsistent match FEN: " + metadata.id);
        }

        Position check_position = position;
        GameHistory history(position);
        if (adjudicate_game(check_position, history).terminal()) {
            throw std::invalid_argument("Match suite position is already terminal: " + metadata.id);
        }

        for (const auto& previous : prepared) {
            if (same_repetition_identity(previous.position, position)) {
                throw std::invalid_argument("Duplicate match suite position: " + metadata.id);
            }
        }
        prepared.push_back({metadata, position});
    }

    if (!config.candidate_audit_jsonl_path.empty() && !config.history_aware_search) {
        throw std::invalid_argument("Candidate audit requires --history-aware-search");
    }
    auto audit = open_audit(config.audit_jsonl_path, "audit JSONL path");
    auto candidate_audit = open_audit(config.candidate_audit_jsonl_path, "candidate audit JSONL path");
    auto root_candidate_audit = open_audit(config.root_candidate_audit_jsonl_path, "root candidate audit JSONL path");
    if (!config.root_candidate_audit_jsonl_path.empty() && !config.history_aware_search) {
        throw std::invalid_argument("Root candidate audit requires --history-aware-search");
    }
    return run_positions(config, prepared, audit.get(), candidate_audit.get(), root_candidate_audit.get());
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
