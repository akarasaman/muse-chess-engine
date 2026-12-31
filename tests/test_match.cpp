#include "muse/match.hpp"

#include "muse/rules.hpp"

#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
#include <sstream>
#include <set>
#include <string>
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

    const MatchConfig default_config{};
    check(default_config.quiescence_search &&
              default_config.quiescence_max_noncheck_plies == 4,
          "MatchConfig defaults to bounded cap4 quiescence");

    const MatchSummary summary = run_paired_match({
        .pairs = 1,
        .node_limit_per_move = 1,
        .max_plies = 2,
        .quiescence_search = false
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

    // F5 Primary has 256 pairs. Exercise the shared config ceiling with a
    // low-cost legacy match; the explicit-position overload uses the same
    // validation and additionally checks the supplied position count.
    const MatchSummary maximum_pair_smoke = run_paired_match({
        .pairs = 256,
        .node_limit_per_move = 1,
        .max_plies = 2
    });
    check(maximum_pair_smoke.games.size() == 512,
          "256-pair match is accepted and produces 512 color-swapped games");
    check(maximum_pair_smoke.truncated + maximum_pair_smoke.draws +
              maximum_pair_smoke.a_wins + maximum_pair_smoke.b_wins == 512,
          "256-pair boundary smoke accounts for every game");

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

    // Auditing is opt-in and must not alter the search or selected move sequence.
    const auto audit_path = std::filesystem::temp_directory_path() /
                            "muse_match_audit_test.jsonl";
    std::filesystem::remove(audit_path);
    MatchConfig audit_config{
        .pairs = 1,
        .node_limit_per_move = 1,
        .max_plies = 2,
        .quiescence_search = false
    };
    const std::vector<MatchPosition> audit_suite{suite.front()};
    const MatchSummary audit_baseline = run_paired_match(audit_config, audit_suite);
    audit_config.audit_jsonl_path = audit_path.string();
    const MatchSummary audit_enabled = run_paired_match(audit_config, audit_suite);
    check(audit_baseline.games.size() == audit_enabled.games.size(),
          "audit on/off preserves game count");
    for (std::size_t game = 0; game < audit_baseline.games.size(); ++game) {
        check(audit_baseline.games[game].moves_uci == audit_enabled.games[game].moves_uci,
              "audit on/off preserves every selected UCI move");
        check(audit_baseline.games[game].outcome == audit_enabled.games[game].outcome &&
                  audit_baseline.games[game].adjudication.reason ==
                      audit_enabled.games[game].adjudication.reason,
              "audit on/off preserves final outcomes and adjudication");
        check(audit_baseline.games[game].evaluator_stats[0].nodes ==
                  audit_enabled.games[game].evaluator_stats[0].nodes &&
                  audit_baseline.games[game].evaluator_stats[1].nodes ==
                  audit_enabled.games[game].evaluator_stats[1].nodes,
              "audit on/off preserves search node decisions");
    }

    std::ifstream audit_input(audit_path);
    check(static_cast<bool>(audit_input), "audit JSONL file is created");
    const std::string audit_text(
        (std::istreambuf_iterator<char>(audit_input)),
        std::istreambuf_iterator<char>());
    check(audit_text.find("\"event\":\"ply\"") != std::string::npos,
          "audit emits per-ply JSONL records");
    check(audit_text.find("\"fen_before\"") != std::string::npos &&
              audit_text.find("\"fen_after\"") != std::string::npos,
          "audit includes exact before and after FEN fields");
    check(audit_text.find("\"chosen_move\"") != std::string::npos &&
              audit_text.find("\"evaluator\"") != std::string::npos &&
              audit_text.find("\"root_score\"") != std::string::npos &&
              audit_text.find("\"stop_reason\"") != std::string::npos,
          "audit includes move, evaluator, and search metrics");
    check(audit_text.find("\"legal_move_count\"") != std::string::npos &&
              audit_text.find("\"legal_moves_avoiding_immediate_repeat\"") !=
                  std::string::npos,
          "audit records legal move alternatives");
    check(audit_text.find("\"occurrence_count_after\"") != std::string::npos &&
              audit_text.find("\"prior_matching_plies\"") != std::string::npos,
          "audit records occurrence counts and matching ply indices");
    check(audit_text.find("\"prior_matching_plies\":[]") != std::string::npos &&
              audit_text.find("\"cycle_length\":null") != std::string::npos,
          "non-repeating game does not emit a false cycle");
    check(audit_text.find("\"event\":\"game_end\"") != std::string::npos,
          "audit emits a game-end adjudication record");
    MatchConfig history_aware_config{
        .pairs = 1,
        .node_limit_per_move = 1,
        .max_plies = 2,
        .audit_jsonl_path = audit_path.string(),
        .history_aware_search = true,
        .quiescence_search = false
    };
    const MatchSummary history_aware_smoke =
        run_paired_match(history_aware_config, audit_suite);
    check(history_aware_smoke.games.size() == 2,
          "history-aware match mode preserves paired game count");
    std::ifstream history_aware_input(audit_path);
    const std::string history_aware_text(
        (std::istreambuf_iterator<char>(history_aware_input)),
        std::istreambuf_iterator<char>());
    check(history_aware_text.find("\"search_mode\":\"history_aware\"") !=
              std::string::npos,
          "audit identifies history-aware search mode");
    // Candidate diagnostics are separately opt-in and require history-aware search.
    const auto candidate_path = std::filesystem::temp_directory_path() /
                                "muse_candidate_audit_test.jsonl";
    std::filesystem::remove(candidate_path);
    MatchConfig candidate_config{
        .pairs = 1,
        .node_limit_per_move = 1,
        .max_plies = 2,
        .candidate_audit_jsonl_path = candidate_path.string(),
        .quiescence_search = false
    };
    bool candidate_mode_rejected = false;
    try {
        (void)run_paired_match(candidate_config, audit_suite);
    } catch (const std::invalid_argument&) {
        candidate_mode_rejected = true;
    }
    check(candidate_mode_rejected,
          "candidate audit cannot run without history-aware search");
    MatchConfig root_trace_config{
        .pairs = 1,
        .node_limit_per_move = 1,
        .max_plies = 2,
        .root_candidate_audit_jsonl_path = candidate_path.string(),
        .quiescence_search = false
    };
    bool root_trace_mode_rejected = false;
    try {
        (void)run_paired_match(root_trace_config, audit_suite);
    } catch (const std::invalid_argument&) {
        root_trace_mode_rejected = true;
    }
    check(root_trace_mode_rejected,
          "root candidate audit cannot run without history-aware search");
    candidate_config.history_aware_search = true;
    const MatchSummary candidate_enabled = run_paired_match(candidate_config, audit_suite);
    check(candidate_enabled.games.size() == audit_baseline.games.size(),
          "candidate diagnostics preserve game count");
    for (std::size_t game = 0; game < audit_baseline.games.size(); ++game) {
        check(candidate_enabled.games[game].moves_uci == history_aware_smoke.games[game].moves_uci,
              "candidate diagnostics do not feed back into ordinary move choice");
        check(candidate_enabled.games[game].outcome == history_aware_smoke.games[game].outcome,
              "candidate diagnostics preserve ordinary game outcomes");
    }
    check(std::filesystem::exists(candidate_path),
          "candidate diagnostic output file is created when enabled");
    std::filesystem::remove(candidate_path);
    std::filesystem::remove(audit_path);

    // Paired QS comparison uses the same evaluator on both sides while assigning
    // full QS to A and bounded cap4 to B; this overrides the normal cap4 default.
    const auto qs_match_path = std::filesystem::temp_directory_path() /
                               "muse_paired_qs_match_test.jsonl";
    std::filesystem::remove(qs_match_path);
    MatchConfig qs_match_config{
        .pairs = 1,
        .node_limit_per_move = 256,
        .max_plies = 2,
        .audit_jsonl_path = qs_match_path.string(),
        .paired_qs_comparison = true,
        .comparison_evaluator = "material",
        .bounded_qs_cap = 4,
        .search_depth_limit = 16
    };
    const MatchSummary qs_match = run_paired_match(qs_match_config, audit_suite);
    check(qs_match.games.size() == 2,
          "paired QS comparison preserves two color-swapped games");
    check(qs_match.games[0].a_color == Color::white &&
              qs_match.games[1].a_color == Color::black,
          "paired QS comparison reverses colors");
    for (const auto& game : qs_match.games) {
        check(game.evaluator_stats[0].searches == 1 &&
                  game.evaluator_stats[1].searches == 1,
              "both QS modes receive one move in the two-ply smoke match");
        check(game.evaluator_stats[0].nodes > 0 &&
                  game.evaluator_stats[1].nodes > 0,
              "both QS modes perform bounded searches");
    }
    std::ifstream qs_match_input(qs_match_path);
    const std::string qs_match_text(
        (std::istreambuf_iterator<char>(qs_match_input)),
        std::istreambuf_iterator<char>());
    check(qs_match_text.find("\"quiescence_mode\":\"full\"") != std::string::npos &&
              qs_match_text.find("\"quiescence_mode\":\"bounded_cap\"") != std::string::npos,
          "paired QS JSONL distinguishes full and bounded search modes");
    check(qs_match_text.find("\"a_cap_hits\"") != std::string::npos &&
              qs_match_text.find("\"b_cap_hits\"") != std::string::npos,
          "paired QS game-end records include per-player cap-hit totals");
    std::filesystem::remove(qs_match_path);

    const std::vector<MatchPosition> f6_metadata_position{
        {"f6_smoke", "quiet", suite.front().fen, "primary", 20261230, 17, 42}
    };
    qs_match_config.pairs = 1;
    qs_match_config.audit_jsonl_path = qs_match_path.string();
    const MatchSummary f6_metadata_smoke =
        run_paired_match(qs_match_config, f6_metadata_position);
    check(f6_metadata_smoke.games.size() == 2,
          "F6 metadata position still produces both color-swapped games");
    std::ifstream f6_audit_input(qs_match_path);
    const std::string f6_audit_text(
        (std::istreambuf_iterator<char>(f6_audit_input)),
        std::istreambuf_iterator<char>());
    check(f6_audit_text.find("\\"source_seed\\":20261230") != std::string::npos &&
              f6_audit_text.find("\\"source_game_index\\":17") != std::string::npos &&
              f6_audit_text.find("\\"source_ply\\":42") != std::string::npos &&
              f6_audit_text.find("\\"split\\":\\"primary\\"") != std::string::npos,
          "paired QS audit preserves F6 source-game provenance");
    std::filesystem::remove(qs_match_path);

    bool invalid_depth_rejected = false;
    try {
        (void)run_paired_match(MatchConfig{.pairs = 1, .search_depth_limit = 128});
    } catch (const std::invalid_argument&) {
        invalid_depth_rejected = true;
    }
    check(invalid_depth_rejected, "search depth above engine maximum is rejected");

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
