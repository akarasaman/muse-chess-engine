#include "muse/search.hpp"

#include <chrono>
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

class RepetitionOnlyZeroEvaluator final : public muse::Evaluator {
public:
    explicit RepetitionOnlyZeroEvaluator(const muse::Position& repeated_child)
        : repeated_child_(repeated_child) {}
    muse::Score evaluate(const muse::Position& position) const override {
        const bool repeated = position.pieces == repeated_child_.pieces &&
                              position.side_to_move == repeated_child_.side_to_move &&
                              position.castling == repeated_child_.castling &&
                              position.en_passant_square == repeated_child_.en_passant_square;
        return repeated ? 0 : -100;
    }
private:
    const muse::Position& repeated_child_;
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
    const auto result = muse::search(start, zero, {.max_depth=3});
    check(result.best_move.has_value(), "nonterminal root returns a move");
    check(result.completed_depth == 3, "iterative deepening completes requested depth");
    check(result.score == 0, "zero evaluator returns zero score");
    check(start == original, "search restores the exact root position");

    auto repeated_position = muse::starting_position();
    const auto repeated = muse::search(repeated_position, zero, {.max_depth=3});
    check(repeated.best_move == result.best_move && repeated.score == result.score &&
          repeated.nodes == result.nodes && repeated.completed_depth == result.completed_depth,
          "identical node-unbounded searches are deterministic");

    auto limited = muse::starting_position();
    const auto limited_original = limited;
    const auto stopped = muse::search(limited, zero, {.max_depth=8, .node_limit=1});
    check(stopped.best_move.has_value(), "node interruption retains legal fallback");
    check(stopped.completed_depth == 0, "interrupted first iteration is not published");
    check(stopped.stop_reason == muse::SearchStopReason::node_limit, "node limit is reported");
    check(stopped.nodes == 1, "node limit is respected");
    check(limited == limited_original, "node interruption restores exact root position");

    auto deeper_limited = muse::starting_position();
    const auto deeper_original = deeper_limited;
    const auto interrupted_depth_two = muse::search(deeper_limited, zero,
                                                     {.max_depth=8, .node_limit=21});
    check(interrupted_depth_two.completed_depth == 1,
          "interrupted depth two retains the completed depth-one result");
    check(interrupted_depth_two.stop_reason == muse::SearchStopReason::node_limit,
          "nested interruption reports node limit");
    check(deeper_limited == deeper_original,
          "nested interruption restores every root position field");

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
    check(muse::parse_fen("7k/8/5KQ1/8/8/8/8/8 w - - 0 1", horizon_mate), "mate-in-one FEN parses");
    const auto mate_in_one = muse::search(horizon_mate, zero, {.max_depth=1});
    check(mate_in_one.best_move.has_value(), "mate-in-one position returns a move");
    check(mate_in_one.score == muse::mate_score - 1,
          "mate at the first child receives the correct ply-adjusted score");

    // This legal KQK position has no mate in one: Kc2+ forces Ka2 and then Qa5#.
    muse::Position mate_in_two_position;
    check(muse::parse_fen("8/8/8/8/8/8/8/k2KQ3 w - - 0 1", mate_in_two_position),
          "mate-in-two FEN parses");
    const auto mate_in_two = muse::search(mate_in_two_position, zero, {.max_depth=3});
    check(mate_in_two.score == muse::mate_score - 3,
          "mate in two is scored below mate in one by two plies");
    check(mate_in_two.score < mate_in_one.score,
          "search prefers the shorter forced mate");

    // From the checked position after Qd4+, Black has only Ka2 before Qb2#.
    muse::Position forced_loss;
    check(muse::parse_fen("8/8/8/8/3Q4/8/8/k1K5 b - - 0 1", forced_loss),
          "forced-loss FEN parses");
    const auto delayed_loss = muse::search(forced_loss, zero, {.max_depth=2});
    check(delayed_loss.score == -muse::mate_score + 2,
          "a forced loss is scored by the actual mate distance");

    // Scores that overlap the mate range are rejected rather than corrupting mate ordering.
    OutOfRangeAfterRootEvaluator invalid_evaluator;
    auto invalid_position = muse::starting_position();
    const auto invalid_original = invalid_position;
    bool rejected_score = false;
    try {
        (void)muse::search(invalid_position, invalid_evaluator, {.max_depth=1});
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
    const auto alpha_beta = muse::search(comparison_position, material, {.max_depth=2});
    check(alpha_beta.score == reference_best, "Alpha-Beta score matches unpruned reference");
    check(alpha_beta.best_move == reference_move, "Alpha-Beta move matches deterministic reference");

    // Root diagnostics classify shared-alpha fail-low returns as upper bounds.
    std::vector<muse::RootCandidateDiagnostic> root_trace;
    auto traced_position = comparison_position;
    const auto traced = muse::search(
        traced_position, material,
        {.max_depth=2, .root_candidate_diagnostics=&root_trace});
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
         .history_aware_repetition=true,
         .repetition_history=second_occurrence_history});
    check(second_occurrence.score == 100,
          "second occurrence is not treated as a draw");

    const auto third_occurrence = muse::search(
        repetition_root, negative,
        {.max_depth=1,
         .history_aware_repetition=true,
         .repetition_history=third_occurrence_history});
    check(third_occurrence.score == 0,
          "third occurrence formed by root history plus search path is a draw");
    const auto forced_third_occurrence = muse::search(
        repetition_root, negative,
        {.max_depth=1,
         .history_aware_repetition=true,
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
             .history_aware_repetition=true,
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
         .history_aware_repetition=true,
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
             .history_aware_repetition=true,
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
         .history_aware_repetition=true,
         .repetition_history={cutoff_history_position}});
    check(cutoff_history_result.completed_depth == 4,
          "history-aware search completes through alpha-beta cutoff paths");
    check(cutoff_history_position == cutoff_history_original,
          "history-aware repetition path unwinds after alpha-beta cutoffs");

    auto explicit_baseline_position = muse::starting_position();
    const auto explicit_baseline = muse::search(
        explicit_baseline_position, zero,
        {.max_depth=3, .history_aware_repetition=false});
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
        {.max_depth=4, .time_limit=std::chrono::milliseconds{1}, .clock_now=fake_now});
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
        {.max_depth=4, .time_limit=std::chrono::milliseconds{3}, .clock_now=tree_now});
    check(tree_timed.stop_reason == muse::SearchStopReason::time_limit,
          "injected clock expires at the first recursive-node poll");
    check(tree_timed.nodes == 2 && tree_timed.completed_depth == 0,
          "recursive-node timeout does not publish an incomplete iteration");
    check(tree_clock_position == tree_clock_original,
          "recursive-node timeout restores the exact root position");

    // A real-clock smoke test complements the deterministic clock test.
    auto timed_position = muse::starting_position();
    const auto timed = muse::search(timed_position, zero,
                                    {.max_depth=40, .time_limit=std::chrono::milliseconds{1}});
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
        {.max_depth=2, .forced_root_move=forced_moves.front()});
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
                           {.max_depth=1, .forced_root_move=illegal_move});
    } catch (const std::invalid_argument&) {
        illegal_forced_rejected = true;
    }
    check(illegal_forced_rejected,
          "forced-root search rejects a move that is not legal at the root");

    // Synthetic history: the first generated move creates a third occurrence.
    auto tie_root = muse::starting_position();
    const auto tie_moves = muse::generate_legal_moves(tie_root);
    check(tie_moves.size() > 1, "tie-break fixture has multiple legal root moves");
    auto repeated_child = tie_root;
    muse::UndoState repeated_undo;
    check(muse::make_move(repeated_child, tie_moves.front(), repeated_undo),
          "tie-break fixture repetition move applies");
    const std::vector<muse::Position> tie_history{
        repeated_child, repeated_child, tie_root};

    auto tie_baseline_position = tie_root;
    const auto tie_baseline = muse::search(
        tie_baseline_position, zero,
        {.max_depth=2, .history_aware_repetition=true,
         .repetition_history=tie_history});
    check(tie_baseline.best_move == tie_moves.front() && tie_baseline.score == 0,
          "baseline retains first generated third-occurrence move on an equal score");

    auto tie_enabled_position = tie_root;
    const auto tie_enabled = muse::search(
        tie_enabled_position, zero,
        {.max_depth=2, .history_aware_repetition=true,
         .repetition_history=tie_history,
         .prefer_non_repetition_on_tie=true});
    check(tie_enabled.tie_break_attempted && tie_enabled.tie_break_completed,
          "non-repetition tie-break runs and completes after a repetition best move");
    check(tie_enabled.best_move == tie_moves[1] && tie_enabled.score == 0,
          "non-repeating exact-score candidate replaces the repetition move");
    check(tie_enabled.tie_break_candidates_researched > 0 &&
              tie_enabled.tie_break_nodes <= 50'000,
          "tie-break shares one bounded auxiliary node budget");
    check(tie_enabled.nodes > tie_baseline.nodes,
          "auxiliary full-window search nodes are included in reported node total");
    check(tie_enabled_position == tie_root,
          "tie-break search restores the exact root position");

    RepetitionOnlyZeroEvaluator repetition_only_zero(repeated_child);
    auto protected_position = tie_root;
    const auto protected_result = muse::search(
        protected_position, repetition_only_zero,
        {.max_depth=2, .history_aware_repetition=true,
         .repetition_history=tie_history,
         .prefer_non_repetition_on_tie=true});
    check(protected_result.best_move == tie_moves.front() &&
              protected_result.score == 0,
          "a lower-scoring non-repetition move never displaces the repetition draw");

    auto tie_interrupted_position = tie_root;
    const auto tie_interrupted = muse::search(
        tie_interrupted_position, zero,
        {.max_depth=2, .node_limit=100,
         .history_aware_repetition=true,
         .repetition_history=tie_history,
         .prefer_non_repetition_on_tie=true});
    check(tie_interrupted.tie_break_attempted &&
              tie_interrupted.tie_break_nodes <= 100,
          "tie-break auxiliary search respects its aggregate node budget");
    check(tie_interrupted_position == tie_root,
          "interrupted tie-break restores the exact root position");

    std::cout << "Search tests passed\n";
    return EXIT_SUCCESS;
}
