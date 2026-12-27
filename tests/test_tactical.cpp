#include "muse/search.hpp"
#include "muse/rules.hpp"
#include "muse/tactical_fixtures.hpp"

#include <cstdlib>
#include <iostream>
#include <string>
#include <algorithm>

namespace {
void check(bool condition, const char* message) {
    if (!condition) {
        std::cerr << "FAIL: " << message << '\n';
        std::exit(EXIT_FAILURE);
    }
}

bool has_move(const std::vector<muse::Move>& moves, muse::Square from,
              muse::Square to, bool promotion = false,
              bool en_passant = false) {
    return std::any_of(moves.begin(), moves.end(),
        [=](const muse::Move& move) {
            return move.from == from && move.to == to &&
                   move.is_promotion == promotion &&
                   move.is_en_passant == en_passant;
        });
}

std::string fen_position_key(std::string_view fen) {
    std::size_t spaces = 0;
    for (std::size_t i = 0; i < fen.size(); ++i) {
        if (fen[i] == ' ' && ++spaces == 3) {
            return std::string(fen.substr(0, i));
        }
    }
    return std::string(fen);
}
}

int main() {
    muse::MaterialEvaluator evaluator;
    const auto& fixtures = muse::tactical_fixtures;

    std::size_t white_to_move = 0;
    std::size_t black_to_move = 0;
    for (std::size_t i = 0; i < fixtures.size(); ++i) {
        check(!fixtures[i].id.empty() && !fixtures[i].category.empty() &&
                  !fixtures[i].rationale.empty(),
              "every fixture has an ID, category, and rationale");
        for (std::size_t j = i + 1; j < fixtures.size(); ++j) {
            check(fixtures[i].id != fixtures[j].id, "fixture IDs are unique");
            check(fen_position_key(fixtures[i].fen) != fen_position_key(fixtures[j].fen),
                  "fixture positions are unique ignoring move counters");
        }
        muse::Position position{};
        check(muse::parse_fen(std::string(fixtures[i].fen), position),
              "tactical fixture FEN parses");
        check(muse::is_position_legal(position),
              "tactical fixture is structurally legal");
        if (position.side_to_move == muse::Color::white) ++white_to_move;
        else ++black_to_move;
        check(!muse::generate_legal_moves(position).empty() ||
                  muse::in_check(position, position.side_to_move),
              "fixture is either playable or a checkmate terminal");
    }
    check(white_to_move > 0 && black_to_move > 0,
          "fixture corpus includes both sides to move");

    // Capture/recapture: White's rook can take the queen on a7, then Black's
    // rook on a8 can recapture on a7.
    muse::Position recapture{};
    check(muse::parse_fen(fixtures[0].fen.data(), recapture), "capture-recapture fixture parses");
    auto recapture_moves = muse::generate_legal_moves(recapture);
    check(has_move(recapture_moves, 8, 48), "capture-recapture first capture is legal");
    muse::UndoState recapture_undo;
    const auto recapture_move = *std::find_if(recapture_moves.begin(), recapture_moves.end(),
        [](const muse::Move& move) { return move.from == 8 && move.to == 48; });
    check(muse::make_move(recapture, recapture_move, recapture_undo),
          "capture-recapture first move applies");
    check(has_move(muse::generate_legal_moves(recapture), 56, 48),
          "opponent has the intended recapture");

    // Hanging major piece: the queen on a7 is attacked by the rook on a2
    // and has no friendly defender on the a-file.
    muse::Position hanging{};
    check(muse::parse_fen(fixtures[1].fen.data(), hanging), "hanging-major fixture parses");
    check(has_move(muse::generate_legal_moves(hanging), 8, 48),
          "hanging queen can be captured by the rook");

    muse::Position en_passant{};
    check(muse::parse_fen(fixtures[2].fen.data(), en_passant), "en-passant fixture parses");
    check(has_move(muse::generate_legal_moves(en_passant), 36, 43, false, true),
          "en-passant capture is a legal generated move");

    // Black makes a quiet king move; White then has a quiet promotion.
    muse::Position quiet_promotion{};
    check(muse::parse_fen(fixtures[3].fen.data(), quiet_promotion), "quiet-promotion fixture parses");
    const auto black_quiet_moves = muse::generate_legal_moves(quiet_promotion);
    check(has_move(black_quiet_moves, 63, 62), "quiet setup king move is legal");
    const auto quiet_setup = *std::find_if(black_quiet_moves.begin(), black_quiet_moves.end(),
        [](const muse::Move& move) { return move.from == 63 && move.to == 62; });
    muse::UndoState quiet_undo;
    check(muse::make_move(quiet_promotion, quiet_setup, quiet_undo),
          "quiet-promotion setup move applies");
    check(has_move(muse::generate_legal_moves(quiet_promotion), 48, 56, true),
          "white has a quiet promotion after the setup move");

    // Black makes a quiet king move; White can capture the rook on b8
    // while promoting from a7.
    muse::Position capture_promotion{};
    check(muse::parse_fen(fixtures[4].fen.data(), capture_promotion), "capture-promotion fixture parses");
    const auto black_capture_setup_moves = muse::generate_legal_moves(capture_promotion);
    check(has_move(black_capture_setup_moves, 63, 62),
          "capture-promotion setup king move is legal");
    const auto capture_setup = *std::find_if(black_capture_setup_moves.begin(),
        black_capture_setup_moves.end(),
        [](const muse::Move& move) { return move.from == 63 && move.to == 62; });
    muse::UndoState capture_undo;
    check(muse::make_move(capture_promotion, capture_setup, capture_undo),
          "capture-promotion setup move applies");
    const auto promotion_moves = muse::generate_legal_moves(capture_promotion);
    check(has_move(promotion_moves, 48, 57, true),
          "white has the intended capture-promotion move");

    // Black is in check and has a legal quiet evasion a1-a2.
    muse::Position checked{};
    check(muse::parse_fen(fixtures[5].fen.data(), checked), "in-check fixture parses");
    check(muse::in_check(checked, muse::Color::black),
          "in-check fixture actually has Black in check");
    const auto evasions = muse::generate_legal_moves(checked);
    check(has_move(evasions, 0, 8), "in-check fixture has the intended quiet evasion");

    // The mate-boundary fixture is non-terminal at the root and has a legal
    // mate-in-one candidate (Qg7).
    muse::Position mate_boundary{};
    check(muse::parse_fen(fixtures[6].fen.data(), mate_boundary), "mate-boundary fixture parses");
    check(!muse::in_check(mate_boundary, muse::Color::white),
          "mate-boundary side to move is not already in check");
    auto mate_moves = muse::generate_legal_moves(mate_boundary);
    check(!mate_moves.empty(), "mate-boundary root is not terminal");
    check(has_move(mate_moves, 46, 54), "mate-in-one queen move is legal");
    const auto mate_move = *std::find_if(mate_moves.begin(), mate_moves.end(),
        [](const muse::Move& move) { return move.from == 46 && move.to == 54; });
    muse::UndoState mate_undo;
    check(muse::make_move(mate_boundary, mate_move, mate_undo),
          "mate-in-one candidate applies");
    check(muse::in_check(mate_boundary, muse::Color::black) &&
              muse::generate_legal_moves(mate_boundary).empty(),
          "mate-in-one candidate actually checkmates");

    for (const auto& fixture : fixtures) {
        const char* fen = fixture.fen.data();
        muse::Position baseline_position{};
        check(muse::parse_fen(fen, baseline_position), "tactical fixture reparses");
        const muse::Position original = baseline_position;
        muse::Position qs_position = baseline_position;

        muse::SearchLimits baseline_limits;
        baseline_limits.max_depth = 2;
        baseline_limits.node_limit = 5'000;
        muse::SearchLimits qs_limits = baseline_limits;
        qs_limits.quiescence_search = true;

        const auto baseline = muse::search(baseline_position, evaluator, baseline_limits);
        const auto quiescence = muse::search(qs_position, evaluator, qs_limits);
        check(baseline_position == original && qs_position == original,
              "both search modes restore every root position field");
        check(baseline.terminal == quiescence.terminal,
              "QS mode preserves root terminal classification");
        check(baseline.nodes > 0 && quiescence.nodes > 0,
              "both comparison modes count root nodes");
        check(baseline.quiescence_nodes == 0,
              "baseline comparison has no quiescence nodes");
        check(quiescence.quiescence_nodes <= quiescence.nodes,
              "quiescence node count is included in total node count");
        check(quiescence.nodes <= qs_limits.node_limit,
              "QS comparison respects the shared node budget");
    }

    std::cout << "Tactical comparison search and fixture audit tests passed\n";
    return EXIT_SUCCESS;
}
