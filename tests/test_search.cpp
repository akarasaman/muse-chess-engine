#include "muse/search.hpp"

#include <chrono>
#include <algorithm>
#include <cstdlib>
#include <iostream>
#include <optional>
#include <stdexcept>

namespace {
void check(bool condition, const char* message) {
    if (!condition) {
        std::cerr << "FAIL: " << message << '\n';
        std::exit(EXIT_FAILURE);
    }
}

class ZeroEvaluator final : public muse::Evaluator {
public:
    muse::Score evaluate(const muse::Position&) const override { return 0; }
};

class NegativeEvaluator final : public muse::Evaluator {
public:
    muse::Score evaluate(const muse::Position&) const override { return -100; }
};

class RejectCheckedEvaluator final : public muse::Evaluator {
public:
    muse::Score evaluate(const muse::Position& position) const override {
        if (muse::in_check(position, position.side_to_move)) {
            throw std::runtime_error("static evaluation called while side to move is in check");
        }
        return 0;
    }
};

class OutOfRangeAfterRootEvaluator final : public muse::Evaluator {
public:
    muse::Score evaluate(const muse::Position&) const override {
        ++calls_;
        return calls_ == 1 ? 0 : muse::max_static_evaluation_score + 1;
    }
private:
    mutable int calls_{0};
};

muse::Score reference_negamax(muse::Position& position, const muse::Evaluator& evaluator,
                              int depth, int ply = 0) {
    const auto moves = muse::generate_legal_moves(position);
    if (moves.empty()) {
        return muse::in_check(position, position.side_to_move) ? -muse::mate_score + ply : 0;
    }
    if (depth == 0) return evaluator.evaluate(position);
    muse::Score best = -muse::search_infinity;
    for (const auto& move : moves) {
        muse::UndoState undo;
        check(muse::make_move(position, move, undo), "reference move applies");
        const auto score = -reference_negamax(position, evaluator, depth - 1, ply + 1);
        muse::unmake_move(position, undo);
        if (score > best) best = score;
    }
    return best;
}
}

int main() {
    ZeroEvaluator zero;
    auto start = muse::starting_position();
    const auto original = start;
    const auto result = muse::search(start, zero, {.max_depth=3, .quiescence_search=false});
    check(result.best_move.has_value(), "nonterminal root returns a move");
    check(result.completed_depth == 3, "iterative deepening completes requested depth");
    check(result.score == 0, "zero evaluator returns zero score");
    check(start == original, "search restores the exact root position");

    auto repeated_position = muse::starting_position();
    const auto repeated = muse::search(repeated_position, zero, {.max_depth=3, .quiescence_search=false});
    check(repeated.best_move == result.best_move && repeated.score == result.score &&
          repeated.nodes == result.nodes && repeated.completed_depth == result.completed_depth,
          "identical node-unbounded searches are deterministic");

    auto limited = muse::starting_position();
    const auto limited_original = limited;
    const auto stopped = muse::search(limited, zero, {.max_depth=8, .node_limit=1, .quiescence_search=false});
    check(stopped.best_move.has_value(), "node interruption retains legal fallback");
    check(stopped.completed_depth == 0, "interrupted first iteration is not published");
    check(stopped.stop_reason == muse::SearchStopReason::node_limit, "node limit is reported");
    check(stopped.nodes == 1, "node limit is respected");
    check(limited == limited_original, "node interruption restores exact root position");

    auto deeper_limited = muse::starting_position();
    const auto deeper_original = deeper_limited;
    const auto interrupted_depth_two = muse::search(deeper_limited, zero,
                                                     {.max_depth=8, .node_limit=21, .quiescence_search=false});
    check(interrupted_depth_two.completed_depth == 1,
          "interrupted depth two retains the completed depth-one result");
    check(interrupted_depth_two.stop_reason == muse::SearchStopReason::node_limit,
          "nested interruption reports node limit");
    check(deeper_limited == deeper_original,
          "nested interruption restores every root position field");

    muse::Position mate;
    check(muse::parse_fen("7k/6Q1/5K2/8/8/8/8/8 b - - 0 1", mate), "mate FEN parses");
    const auto mate_result = muse::search(mate, zero, {.max_depth=4, .quiescence_search=false});
    check(mate_result.terminal && !mate_result.best_move, "checkmate root is explicit terminal");
    check(mate_result.score == -muse::mate_score, "checkmate root receives negative mate score");

    muse::Position stale;
    check(muse::parse_fen("7k/5Q2/5K2/8/8/8/8/8 b - - 0 1", stale), "stalemate FEN parses");
    const auto stale_result = muse::search(stale, zero, {.max_depth=4, .quiescence_search=false});
    check(stale_result.terminal && !stale_result.best_move, "stalemate root is explicit terminal");
    check(stale_result.score == 0, "stalemate is a draw");

    muse::Position horizon_mate;
    check(muse::parse_fen("7k/8/5KQ1/8/8/8/8/8 w - - 0 1", horizon_mate), "mate-in-one FEN parses");
    const auto mate_in_one = muse::search(horizon_mate, zero, {.max_depth=1, .quiescence_search=false});
    check(mate_in_one.best_move.has_value(), "mate-in-one position returns a move");
    check(mate_in_one.score == muse::mate_score - 1,
          "mate at the first child receives the correct ply-adjusted score");

    // This legal KQK position has no mate in one: Kc2+ forces Ka2 and then Qa5#.
    muse::Position mate_in_two_position;
    check(muse::parse_fen("8/8/8/8/8/8/8/k2KQ3 w - - 0 1", mate_in_two_position),
          "mate-in-two FEN parses");
    const auto mate_in_two = muse::search(mate_in_two_position, zero, {.max_depth=3, .quiescence_search=false});
    check(mate_in_two.score == muse::mate_score - 3,
          "mate in two is scored below mate in one by two plies");
    check(mate_in_two.score < mate_in_one.score,
          "search prefers the shorter forced mate");

    // From the checked position after Qd4+, Black has only Ka2 before Qb2#.
    muse::Position forced_loss;
    check(muse::parse_fen("8/8/8/8/3Q4/8/8/k1K5 b - - 0 1", forced_loss),
          "forced-loss FEN parses");
    const auto delayed_loss = muse::search(forced_loss, zero, {.max_depth=2, .quiescence_search=false});
    check(delayed_loss.score == -muse::mate_score + 2,
          "a forced loss is scored by the actual mate distance");

    // Scores that overlap the mate range are rejected rather than corrupting mate ordering.
    OutOfRangeAfterRootEvaluator invalid_evaluator;
    auto invalid_position = muse::starting_position();
    const auto invalid_original = invalid_position;
    bool rejected_score = false;
    try {
        (void)muse::search(invalid_position, invalid_evaluator, {.max_depth=1, .quiescence_search=false});
    } catch (const std::out_of_range&) {
        rejected_score = true;
    }
    check(rejected_score, "out-of-range static evaluation inside the search tree is rejected");
    check(invalid_position == invalid_original,
          "invalid evaluator score does not alter the root position");

    // Alpha-Beta must preserve the unpruned full-window root score and stable first-best move.
    muse::MaterialEvaluator material;
    muse::Position comparison_position;
    check(muse::parse_fen("q3k3/8/8/8/8/8/8/R3K3 w - - 0 1", comparison_position),
          "material-tactic comparison FEN parses");
    check(material.evaluate(comparison_position) == -400,
          "material evaluator reports score from White's side-to-move perspective");
    comparison_position.side_to_move = muse::Color::black;
    check(material.evaluate(comparison_position) == 400,
          "material evaluator reverses score for Black to move");
    comparison_position.side_to_move = muse::Color::white;
    const auto comparison_moves = muse::generate_legal_moves(comparison_position);
    muse::Score reference_best = -muse::search_infinity;
    std::optional<muse::Move> reference_move;
    for (const auto& move : comparison_moves) {
        muse::UndoState undo;
        check(muse::make_move(comparison_position, move, undo), "reference root move applies");
        const auto score = -reference_negamax(comparison_position, material, 2, 1);
        muse::unmake_move(comparison_position, undo);
        if (!reference_move || score > reference_best) {
            reference_best = score;
            reference_move = move;
        }
    }
    const auto alpha_beta = muse::search(comparison_position, material, {.max_depth=2, .quiescence_search=false});
    check(alpha_beta.score == reference_best, "Alpha-Beta score matches unpruned reference");
    check(alpha_beta.best_move == reference_move, "Alpha-Beta move matches deterministic reference");

    // Root diagnostics classify shared-alpha fail-low returns as upper bounds.
    std::vector<muse::RootCandidateDiagnostic> root_trace;
    auto traced_position = comparison_position;
    const auto traced = muse::search(
        traced_position, material,
        {.max_depth=2, .quiescence_search=false, .root_candidate_diagnostics=&root_trace});
    check(traced.best_move == alpha_beta.best_move && traced.score == alpha_beta.score &&
              traced.nodes == alpha_beta.nodes,
          "root diagnostics do not change search result or node count");
    check(!root_trace.empty(), "root diagnostics capture candidate records");
    bool saw_upper_bound = false;
    bool saw_exact = false;
    for (const auto& item : root_trace) {
        saw_upper_bound = saw_upper_bound ||
            item.status == muse::RootCandidateScoreStatus::upper_bound;
        saw_exact = saw_exact || item.status == muse::RootCandidateScoreStatus::exact;
        if (item.status == muse::RootCandidateScoreStatus::upper_bound) {
            check(item.score <= item.alpha_before,
                  "upper-bound candidate did not exceed its original alpha");
        }
    }
    check(saw_exact && saw_upper_bound,
          "root trace distinguishes exact improvements from shared-alpha upper bounds");

    // Exact history-aware repetition: one prior occurrence plus the current search
    // node is only the second occurrence; two prior occurrences plus the current
    // search node is the third occurrence and therefore a draw.
    NegativeEvaluator negative;
    auto repetition_root = muse::starting_position();
    const auto repetition_root_moves = muse::generate_legal_moves(repetition_root);
    std::vector<muse::Position> second_occurrence_history;
    std::vector<muse::Position> third_occurrence_history;
    for (const auto& move : repetition_root_moves) {
        auto child = repetition_root;
        muse::UndoState child_undo;
        check(muse::make_move(child, move, child_undo),
              "history fixture root move applies");
        second_occurrence_history.push_back(child);
        third_occurrence_history.push_back(child);
        third_occurrence_history.push_back(child);
    }
    second_occurrence_history.push_back(repetition_root);
    third_occurrence_history.push_back(repetition_root);

    const auto second_occurrence = muse::search(
        repetition_root, negative,
        {.max_depth=1,
         .history_aware_repetition=true, .quiescence_search=false,
         .repetition_history=second_occurrence_history});
    check(second_occurrence.score == 100,
          "second occurrence is not treated as a draw");

    const auto third_occurrence = muse::search(
        repetition_root, negative,
        {.max_depth=1,
         .history_aware_repetition=true, .quiescence_search=false,
         .repetition_history=third_occurrence_history});
    check(third_occurrence.score == 0,
          "third occurrence formed by root history plus search path is a draw");
    const auto forced_third_occurrence = muse::search(
        repetition_root, negative,
        {.max_depth=1,
         .history_aware_repetition=true, .quiescence_search=false,
         .repetition_history=third_occurrence_history,
         .forced_root_move=repetition_root_moves.front()});
    check(forced_third_occurrence.best_move == repetition_root_moves.front() &&
              forced_third_occurrence.score == 0,
          "forced candidate search preserves history-aware draw and root perspective");

    auto invalid_history_position = muse::starting_position();
    invalid_history_position.side_to_move = muse::Color::black;
    bool invalid_history_rejected = false;
    try {
        (void)muse::search(
            invalid_history_position, negative,
            {.max_depth=1,
             .history_aware_repetition=true, .quiescence_search=false,
             .repetition_history=second_occurrence_history});
    } catch (const std::invalid_argument&) {
        invalid_history_rejected = true;
    }
    check(invalid_history_rejected,
          "history-aware search requires the root position as history tail");

    auto interrupted_history_position = muse::starting_position();
    const auto interrupted_history_original = interrupted_history_position;
    const auto interrupted_history = muse::search(
        interrupted_history_position, negative,
        {.max_depth=4,
         .node_limit=2,
         .history_aware_repetition=true, .quiescence_search=false,
         .repetition_history={interrupted_history_position}});
    check(interrupted_history.stop_reason == muse::SearchStopReason::node_limit,
          "history-aware search reports node-limit interruption");
    check(interrupted_history_position == interrupted_history_original,
          "history-aware search restores position after interruption");

    OutOfRangeAfterRootEvaluator throwing_history_evaluator;
    auto throwing_history_position = muse::starting_position();
    const auto throwing_history_original = throwing_history_position;
    bool history_exception_observed = false;
    try {
        (void)muse::search(
            throwing_history_position, throwing_history_evaluator,
            {.max_depth=2,
             .history_aware_repetition=true, .quiescence_search=false,
             .repetition_history={throwing_history_position}});
    } catch (const std::out_of_range&) {
        history_exception_observed = true;
    }
    check(history_exception_observed,
          "history-aware recursive evaluator exception propagates");
    check(throwing_history_position == throwing_history_original,
          "history-aware repetition path unwinds after exception");

    auto cutoff_history_position = muse::starting_position();
    const auto cutoff_history_original = cutoff_history_position;
    const auto cutoff_history_result = muse::search(
        cutoff_history_position, negative,
        {.max_depth=4,
         .history_aware_repetition=true, .quiescence_search=false,
         .repetition_history={cutoff_history_position}});
    check(cutoff_history_result.completed_depth == 4,
          "history-aware search completes through alpha-beta cutoff paths");
    check(cutoff_history_position == cutoff_history_original,
          "history-aware repetition path unwinds after alpha-beta cutoffs");

    auto explicit_baseline_position = muse::starting_position();
    const auto explicit_baseline = muse::search(
        explicit_baseline_position, zero,
        {.max_depth=3, .history_aware_repetition=false, .quiescence_search=false});
    check(explicit_baseline.best_move == result.best_move &&
              explicit_baseline.score == result.score &&
              explicit_baseline.nodes == result.nodes,
          "disabled history-aware mode preserves baseline search behavior");

    // Clock injection makes expiry at root setup deterministic and independent of host speed.
    int fake_clock_calls = 0;
    const auto fake_now = [&fake_clock_calls] {
        ++fake_clock_calls;
        return std::chrono::steady_clock::time_point{} +
               std::chrono::milliseconds{10 * fake_clock_calls};
    };
    auto fake_clock_position = muse::starting_position();
    const auto fake_clock_original = fake_clock_position;
    const auto fake_timed = muse::search(
        fake_clock_position, zero,
        {.max_depth=4, .time_limit=std::chrono::milliseconds{1}, .clock_now=fake_now, .quiescence_search=false});
    check(fake_timed.stop_reason == muse::SearchStopReason::time_limit,
          "injected clock deterministically triggers the deadline");
    check(fake_timed.completed_depth == 0 && fake_timed.best_move.has_value(),
          "root deadline keeps a legal fallback without publishing a depth");
    check(fake_timed.nodes == 1, "root deadline is checked before entering the search tree");
    check(fake_clock_position == fake_clock_original,
          "root deadline preserves the exact position");

    // The same injected clock can expire at the first recursive node deterministically.
    int tree_clock_calls = 0;
    const auto tree_now = [&tree_clock_calls] {
        return std::chrono::steady_clock::time_point{} +
               std::chrono::milliseconds{tree_clock_calls++};
    };
    auto tree_clock_position = muse::starting_position();
    const auto tree_clock_original = tree_clock_position;
    const auto tree_timed = muse::search(
        tree_clock_position, zero,
        {.max_depth=4, .time_limit=std::chrono::milliseconds{3}, .clock_now=tree_now, .quiescence_search=false});
    check(tree_timed.stop_reason == muse::SearchStopReason::time_limit,
          "injected clock expires at the first recursive-node poll");
    check(tree_timed.nodes == 2 && tree_timed.completed_depth == 0,
          "recursive-node timeout does not publish an incomplete iteration");
    check(tree_clock_position == tree_clock_original,
          "recursive-node timeout restores the exact root position");

    // A real-clock smoke test complements the deterministic clock test.
    auto timed_position = muse::starting_position();
    const auto timed = muse::search(timed_position, zero,
                                    {.max_depth=40, .time_limit=std::chrono::milliseconds{1}, .quiescence_search=false});
    check(timed.best_move.has_value(), "timed search retains a legal move");
    check(timed.stop_reason == muse::SearchStopReason::time_limit,
          "real-clock smoke test reaches its deadline");
    check(timed.elapsed < std::chrono::milliseconds{500}, "timed search has bounded elapsed time");
    check(timed_position == muse::starting_position(),
          "real-clock interruption restores the exact root position");

    // Diagnostic forced-root mode evaluates exactly one legal candidate and keeps
    // the returned score in the original root side-to-move perspective.
    auto forced_position = muse::starting_position();
    const auto forced_original = forced_position;
    const auto forced_moves = muse::generate_legal_moves(forced_position);
    const auto forced = muse::search(
        forced_position, zero,
        {.max_depth=2, .quiescence_search=false, .forced_root_move=forced_moves.front()});
    check(forced.best_move == forced_moves.front(),
          "forced-root search returns the requested legal candidate");
    check(forced.completed_depth == 2 && forced.stop_reason == muse::SearchStopReason::depth_limit,
          "forced-root search completes the requested fixed depth");
    check(forced_position == forced_original,
          "forced-root candidate search restores the root position");

    auto illegal_forced_position = muse::starting_position();
    muse::Move illegal_move{};
    illegal_move.from = 0;
    illegal_move.to = 63;
    bool illegal_forced_rejected = false;
    try {
        (void)muse::search(illegal_forced_position, zero,
                           {.max_depth=1, .quiescence_search=false, .forced_root_move=illegal_move});
    } catch (const std::invalid_argument&) {
        illegal_forced_rejected = true;
    }
    check(illegal_forced_rejected,
          "forced-root search rejects a move that is not legal at the root");


    // Legacy-behavior unit tests opt out explicitly; default adoption is tested below.
    auto qs_disabled_position = muse::starting_position();
    const auto qs_disabled = muse::search(qs_disabled_position, zero, {.max_depth=3, .quiescence_search=false});
    check(qs_disabled.quiescence_nodes == 0 &&
              qs_disabled.best_move == result.best_move &&
              qs_disabled.score == result.score &&
              qs_disabled.nodes == result.nodes,
          "quiescence disabled preserves baseline result and reports zero QS nodes");

    // The public default is bounded cap4; explicit opt-out remains available.
    muse::SearchLimits default_limits;
    check(default_limits.quiescence_search &&
              default_limits.quiescence_max_noncheck_plies == 4,
          "SearchLimits defaults to bounded cap4 quiescence");
    muse::Position default_qs_position;
    check(muse::parse_fen("r6k/q7/8/8/8/8/R7/7K w - - 0 1", default_qs_position),
          "default-QS capture fixture parses");
    const auto default_qs = muse::search(default_qs_position, material,
                                         {.max_depth=1});
    check(default_qs.quiescence_nodes > 0 &&
              default_qs.quiescence_cap_hits > 0,
          "default search activates bounded cap4 quiescence");
    const auto explicit_off = muse::search(default_qs_position, material,
        {.max_depth=1, .quiescence_search=false});
    check(explicit_off.quiescence_nodes == 0,
          "explicit QS-off control disables quiescence");

    // A rook capture that can be immediately recaptured is resolved beyond depth one.
    muse::Position recapture;
    check(muse::parse_fen("r6k/q7/8/8/8/8/R7/7K w - - 0 1", recapture),
          "capture-recapture FEN parses");
    const auto recapture_moves = muse::generate_legal_moves(recapture);
    const auto rook_takes_queen = std::find_if(recapture_moves.begin(), recapture_moves.end(),
        [](const muse::Move& move) { return move.from == 8 && move.to == 48; });
    check(rook_takes_queen != recapture_moves.end(), "rook capture of queen is legal");
    const auto recapture_baseline = muse::search(
        recapture, material, {.max_depth=1, .quiescence_search=false, .forced_root_move=*rook_takes_queen});
    const auto recapture_qs = muse::search(
        recapture, material,
        {.max_depth=1, .quiescence_search=true, .quiescence_max_noncheck_plies=0, .forced_root_move=*rook_takes_queen});
    check(recapture_baseline.score == 0 && recapture_qs.score == -500,
          "quiescence sees the immediate rook recapture beyond the nominal horizon");
    check(recapture_qs.quiescence_nodes > 0,
          "quiescence capture line contributes to the QS node count");

    // En-passant is a capture even though the destination square is empty.
    muse::Position en_passant;
    check(muse::parse_fen("7k/3p4/8/4P3/8/8/8/7K b - - 0 1", en_passant),
          "en-passant fixture FEN parses");
    const auto ep_moves = muse::generate_legal_moves(en_passant);
    const auto double_push = std::find_if(ep_moves.begin(), ep_moves.end(),
        [](const muse::Move& move) { return move.from == 51 && move.to == 35; });
    check(double_push != ep_moves.end(), "black double pawn push is legal");
    const auto ep_baseline = muse::search(
        en_passant, material, {.max_depth=1, .quiescence_search=false, .forced_root_move=*double_push});
    const auto ep_qs = muse::search(
        en_passant, material,
        {.max_depth=1, .quiescence_search=true, .quiescence_max_noncheck_plies=0, .forced_root_move=*double_push});
    check(ep_qs.score < ep_baseline.score,
          "quiescence searches en-passant capture at the horizon");

    // Quiet promotion is forcing even though the destination square is empty.
    muse::Position quiet_promotion;
    check(muse::parse_fen("7k/P7/8/8/8/8/8/7K b - - 0 1", quiet_promotion),
          "quiet-promotion fixture FEN parses");
    const auto quiet_promotion_moves = muse::generate_legal_moves(quiet_promotion);
    const auto king_step = std::find_if(quiet_promotion_moves.begin(), quiet_promotion_moves.end(),
        [](const muse::Move& move) { return move.from == 63 && move.to == 62; });
    check(king_step != quiet_promotion_moves.end(), "black king step is legal");
    const auto quiet_promo_baseline = muse::search(
        quiet_promotion, material, {.max_depth=1, .quiescence_search=false, .forced_root_move=*king_step});
    const auto quiet_promo_qs = muse::search(
        quiet_promotion, material,
        {.max_depth=1, .quiescence_search=true, .quiescence_max_noncheck_plies=0, .forced_root_move=*king_step});
    check(quiet_promo_qs.score < quiet_promo_baseline.score,
          "quiescence searches a quiet promotion at the horizon");

    // Capture-promotion is also forcing.
    muse::Position capture_promotion;
    check(muse::parse_fen("1r5k/P7/8/8/8/8/8/7K b - - 0 1", capture_promotion),
          "capture-promotion fixture FEN parses");
    const auto capture_promotion_moves = muse::generate_legal_moves(capture_promotion);
    const auto king_step_for_capture_promo = std::find_if(
        capture_promotion_moves.begin(), capture_promotion_moves.end(),
        [](const muse::Move& move) { return move.from == 63 && move.to == 62; });
    check(king_step_for_capture_promo != capture_promotion_moves.end(),
          "capture-promotion setup king step is legal");
    const auto capture_promo_baseline = muse::search(
        capture_promotion, material,
        {.max_depth=1, .quiescence_search=false, .forced_root_move=*king_step_for_capture_promo});
    const auto capture_promo_qs = muse::search(
        capture_promotion, material,
        {.max_depth=1, .quiescence_search=true, .quiescence_max_noncheck_plies=0,
         .forced_root_move=*king_step_for_capture_promo});
    check(capture_promo_qs.score < capture_promo_baseline.score,
          "quiescence searches capture-promotion at the horizon");

    // A checked horizon node must search legal evasions without stand-pat evaluation.
    RejectCheckedEvaluator reject_checked;
    muse::Position checked_horizon;
    check(muse::parse_fen("4k3/8/8/8/8/8/1Q6/4K3 w - - 0 1", checked_horizon),
          "quiet-evasion fixture FEN parses");
    const auto checking_moves = muse::generate_legal_moves(checked_horizon);
    const auto queen_check = std::find_if(checking_moves.begin(), checking_moves.end(),
        [](const muse::Move& move) { return move.from == 9 && move.to == 33; });
    check(queen_check != checking_moves.end(), "queen checking move is legal");
    const auto checked_result = muse::search(
        checked_horizon, reject_checked,
        {.max_depth=1, .quiescence_search=true, .quiescence_max_noncheck_plies=0, .forced_root_move=*queen_check});
    check(checked_result.completed_depth == 1 && checked_result.quiescence_nodes > 1,
          "in-check quiescence searches at least one legal evasion");

    // A bounded QS budget must not cut off a node that is in check.
    auto bounded_check_position = checked_horizon;
    const auto bounded_check_original = bounded_check_position;
    const auto bounded_check_result = muse::search(
        bounded_check_position, reject_checked,
        {.max_depth=1, .quiescence_search=true,
         .quiescence_max_noncheck_plies=1, .forced_root_move=*queen_check});
    check(bounded_check_result.completed_depth == 1 &&
              bounded_check_result.quiescence_nodes == checked_result.quiescence_nodes,
          "bounded QS still searches the complete checked-node evasion sequence");
    check(bounded_check_position == bounded_check_original,
          "bounded checked-node search restores the exact root position");

    // The counter records each non-check QS node where the configured cap is reached.
    auto cap_hit_position = recapture;
    const auto cap_hit_result = muse::search(
        cap_hit_position, material,
        {.max_depth=1, .quiescence_search=true,
         .quiescence_max_noncheck_plies=1, .forced_root_move=*rook_takes_queen});
    check(cap_hit_result.quiescence_cap_hits > 0,
          "bounded QS reports when its non-check ply cap is reached");

    // A zero cap is the explicit full-QS setting and must be result-identical.
    auto zero_cap_position = recapture;
    const auto zero_cap = muse::search(
        zero_cap_position, material,
        {.max_depth=1, .quiescence_search=true,
         .quiescence_max_noncheck_plies=0, .forced_root_move=*rook_takes_queen});
    check(zero_cap.score == recapture_qs.score &&
              zero_cap.best_move == recapture_qs.best_move &&
              zero_cap.nodes == recapture_qs.nodes &&
              zero_cap.quiescence_nodes == recapture_qs.quiescence_nodes,
          "zero bounded-QS cap is identical to full QS");

    // Mate at the horizon is detected before any static evaluation.
    muse::Position horizon_mate_qs;
    check(muse::parse_fen("7k/8/5KQ1/8/8/8/8/8 w - - 0 1", horizon_mate_qs),
          "quiescence mate-in-one FEN parses");
    const auto mate_qs = muse::search(
        horizon_mate_qs, zero, {.max_depth=1, .quiescence_search=true, .quiescence_max_noncheck_plies=0});
    check(mate_qs.score == muse::mate_score - 1,
          "quiescence preserves mate-distance scoring at the horizon");

    // QS nodes share the ordinary node cap and all moves unwind on interruption.
    muse::Position qs_limited_position;
    check(muse::parse_fen("r6k/q7/8/8/8/8/R7/7K w - - 0 1", qs_limited_position),
          "QS node-limit fixture parses");
    const auto qs_limited_original = qs_limited_position;
    const auto qs_limited_moves = muse::generate_legal_moves(qs_limited_position);
    const auto qs_limited_capture = std::find_if(qs_limited_moves.begin(), qs_limited_moves.end(),
        [](const muse::Move& move) { return move.from == 8 && move.to == 48; });
    check(qs_limited_capture != qs_limited_moves.end(), "QS node-limit capture exists");
    const auto qs_limited = muse::search(
        qs_limited_position, material,
        {.max_depth=1, .node_limit=2, .quiescence_search=true, .quiescence_max_noncheck_plies=0,
         .forced_root_move=*qs_limited_capture});
    check(qs_limited.stop_reason == muse::SearchStopReason::node_limit &&
              qs_limited.nodes <= 2,
          "quiescence respects the shared total node limit");
    check(qs_limited_position == qs_limited_original,
          "quiescence node-limit interruption restores the exact root position");


    // Stalemate at the quiescence boundary is a draw, not a stand-pat evaluation.
    muse::Position horizon_stalemate;
    check(muse::parse_fen("7k/8/5KQ1/8/8/8/8/8 w - - 0 1", horizon_stalemate),
          "quiescence stalemate-in-one FEN parses");
    const auto stalemate_moves = muse::generate_legal_moves(horizon_stalemate);
    const auto stalemating_move = std::find_if(stalemate_moves.begin(), stalemate_moves.end(),
        [](const muse::Move& move) { return move.from == 46 && move.to == 53; });
    check(stalemating_move != stalemate_moves.end(), "stalemating queen move is legal");
    const auto stalemate_qs = muse::search(
        horizon_stalemate, zero,
        {.max_depth=1, .quiescence_search=true, .quiescence_max_noncheck_plies=0, .forced_root_move=*stalemating_move});
    check(stalemate_qs.score == 0,
          "quiescence detects stalemate before stand-pat evaluation");

    // Evaluator exceptions inside QS propagate while every move is restored.
    OutOfRangeAfterRootEvaluator qs_throwing_evaluator;
    auto qs_throwing_position = muse::starting_position();
    const auto qs_throwing_original = qs_throwing_position;
    bool qs_exception_observed = false;
    try {
        (void)muse::search(qs_throwing_position, qs_throwing_evaluator,
                           {.max_depth=1, .quiescence_search=true, .quiescence_max_noncheck_plies=0});
    } catch (const std::out_of_range&) {
        qs_exception_observed = true;
    }
    check(qs_exception_observed, "quiescence evaluator exception propagates");
    check(qs_throwing_position == qs_throwing_original,
          "quiescence evaluator exception restores the exact root position");

    // An injected clock expires on the first QS node, using the same global deadline.
    int qs_clock_calls = 0;
    const auto qs_clock = [&qs_clock_calls] {
        ++qs_clock_calls;
        return std::chrono::steady_clock::time_point{} +
               (qs_clock_calls >= 4 ? std::chrono::milliseconds{2}
                                    : std::chrono::milliseconds{0});
    };
    auto qs_timed_position = muse::starting_position();
    const auto qs_timed_original = qs_timed_position;
    const auto qs_timed = muse::search(
        qs_timed_position, zero,
        {.max_depth=1, .time_limit=std::chrono::milliseconds{1},
         .clock_now=qs_clock, .quiescence_search=true, .quiescence_max_noncheck_plies=0});
    check(qs_timed.stop_reason == muse::SearchStopReason::time_limit,
          "quiescence observes the existing search deadline");
    check(qs_timed_position == qs_timed_original,
          "quiescence deadline interruption restores the exact root position");

    std::cout << "Search tests passed\n";
    return EXIT_SUCCESS;
}
