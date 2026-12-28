#include "muse/search.hpp"
#include "muse/rules.hpp"
#include "muse/tactical_fixtures.hpp"
#include "muse/long_exchange_fixtures.hpp"
#include "muse/heldout_exchange_fixtures.hpp"

#include <cstdlib>
#include <iostream>
#include <string>
#include <algorithm>
#include <sstream>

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

    check(fixtures.size() == 32, "expanded corpus contains exactly 32 fixtures");
    std::size_t tactical_count = 0;
    std::size_t control_count = 0;
    std::size_t capture_count = 0, hanging_count = 0, fork_count = 0;
    std::size_t pin_count = 0, ep_count = 0, promotion_count = 0;
    std::size_t check_count = 0, mate_count = 0;
    for (const auto& fixture : fixtures) {
        if (fixture.category == "quiet_control") ++control_count;
        else ++tactical_count;
        if (fixture.category == "capture_recapture") ++capture_count;
        else if (fixture.category == "hanging_piece") ++hanging_count;
        else if (fixture.category == "fork") ++fork_count;
        else if (fixture.category == "pin") ++pin_count;
        else if (fixture.category == "en_passant") ++ep_count;
        else if (fixture.category == "promotion") ++promotion_count;
        else if (fixture.category == "in_check_evasion") ++check_count;
        else if (fixture.category == "mate_boundary") ++mate_count;
    }
    check(tactical_count == 24 && control_count == 8,
          "corpus contains 24 tactical positions and 8 quiet controls");
    check(capture_count == 3 && hanging_count == 4 && fork_count == 4 &&
              pin_count == 4 && ep_count == 3 && promotion_count == 4 &&
              check_count == 1 && mate_count == 1,
          "tactical corpus has the frozen eight-motif distribution");

    const auto load_fixture = [&](std::string_view id) {
        muse::Position position{};
        bool found = false;
        for (const auto& fixture : fixtures) {
            if (fixture.id == id) {
                check(muse::parse_fen(std::string(fixture.fen), position),
                      "named motif fixture parses");
                found = true;
                break;
            }
        }
        check(found, "named motif fixture exists");
        return position;
    };

    // Every quiet control is non-check and has no immediate capture,
    // promotion, or en-passant move.
    for (const auto& fixture : fixtures) {
        if (fixture.category != "quiet_control") continue;
        muse::Position position{};
        check(muse::parse_fen(std::string(fixture.fen), position),
              "quiet control parses");
        check(!muse::in_check(position, position.side_to_move),
              "quiet control side to move is not in check");
        for (const auto& move : muse::generate_legal_moves(position)) {
            check(muse::piece_at(position, move.to) == muse::Piece::none &&
                      !move.is_promotion && !move.is_en_passant,
                  "quiet control has no immediate tactical capture or promotion");
        }
    }

    // The four fork positions must have one white knight attacking both
    // designated enemy major pieces.
    const auto check_fork = [&](std::string_view id, muse::Square first,
                                muse::Square second) {
        const auto position = load_fixture(id);
        check(muse::is_square_attacked(position, first, muse::Color::white) &&
                  muse::is_square_attacked(position, second, muse::Color::white),
              "fork fixture knight attacks both target pieces");
    };
    check_fork("fork_knight_c3", 35, 28);
    check_fork("fork_knight_f3", 38, 31);
    check_fork("fork_knight_b4", 42, 35);
    check_fork("fork_knight_d4", 37, 21);

    // In each pin fixture the white slider attacks the blocker, while the
    // black king behind that blocker is not directly attacked.
    const auto check_pin = [&](std::string_view id, muse::Square blocker,
                               muse::Square king) {
        const auto position = load_fixture(id);
        check(muse::is_square_attacked(position, blocker, muse::Color::white),
              "pin fixture attacks the intervening knight");
        check(!muse::is_square_attacked(position, king, muse::Color::white),
              "pin blocker shields the king behind it");
    };
    check_pin("pin_bishop_g5", 45, 52);
    check_pin("pin_bishop_c4", 35, 44);
    check_pin("pin_rook_e1", 44, 60);
    check_pin("pin_bishop_f4", 36, 43);

    // Every added hanging-major-piece fixture has a legal capture of the
    // attacked queen.
    const auto check_hanging = [&](std::string_view id, muse::Square from,
                                   muse::Square target) {
        auto position = load_fixture(id);
        check(muse::is_square_attacked(position, target, muse::Color::white) &&
                  has_move(muse::generate_legal_moves(position), from, target),
              "hanging major piece is attacked and legally capturable");
    };
    check_hanging("hanging_major_piece_h_file", 15, 55);
    check_hanging("hanging_major_piece_h3", 7, 23);
    check_hanging("hanging_major_piece_a4", 0, 24);

    // Both sides' en-passant targets are present as actual legal generated moves.
    auto ep_black_d3 = load_fixture("en_passant_black_d3");
    check(has_move(muse::generate_legal_moves(ep_black_d3), 28, 19, false, true),
          "black e4xd3 en passant is legal");
    auto ep_black_c3 = load_fixture("en_passant_black_c3");
    check(has_move(muse::generate_legal_moves(ep_black_c3), 26, 19, false, true),
          "black c4xd3 en passant is legal");

    auto promotion_white = load_fixture("promotion_white_direct");
    check(has_move(muse::generate_legal_moves(promotion_white), 48, 56, true),
          "white direct promotion is legal");
    auto promotion_black = load_fixture("promotion_black_direct");
    check(has_move(muse::generate_legal_moves(promotion_black), 8, 0, true),
          "black direct promotion is legal");

    // Capture/recapture variants must permit the first capture and recapture.
    const auto check_recapture = [&](std::string_view id, muse::Square from,
                                     muse::Square target, muse::Square recapturer) {
        auto position = load_fixture(id);
        const auto moves = muse::generate_legal_moves(position);
        check(has_move(moves, from, target), "recapture fixture first capture is legal");
        const auto first = *std::find_if(moves.begin(), moves.end(),
            [&](const muse::Move& move) { return move.from == from && move.to == target; });
        muse::UndoState undo;
        check(muse::make_move(position, first, undo), "recapture fixture capture applies");
        check(has_move(muse::generate_legal_moves(position), recapturer, target),
              "recapture fixture opponent can recapture");
    };
    check_recapture("capture_recapture_b_file", 9, 49, 57);
    check_recapture("capture_recapture_c_file", 10, 50, 58);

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


    // Replay every documented long-exchange line. Every ply is a legal
    // non-check capture, so the fixture proves the intended chain length.
    for (const auto& fixture : muse::long_exchange_fixtures) {
        muse::Position position{};
        check(muse::parse_fen(std::string(fixture.fen), position),
              "long-exchange fixture FEN parses");
        check(muse::is_position_legal(position),
              "long-exchange fixture position is legal");
        std::istringstream line{std::string(fixture.exchange_line)};
        std::string uci;
        std::size_t captures = 0;
        while (line >> uci) {
            check(uci.size() == 4,
                  "long-exchange move uses coordinate notation");
            const auto square = [](char file, char rank) -> muse::Square {
                return static_cast<muse::Square>((rank - '1') * 8 + (file - 'a'));
            };
            const muse::Square from = square(uci[0], uci[1]);
            const muse::Square to = square(uci[2], uci[3]);
            check(from < 64 && to < 64, "long-exchange move squares are in range");
            check(!muse::in_check(position, position.side_to_move),
                  "long-exchange ply starts outside check");
            check(muse::piece_at(position, to) != muse::Piece::none,
                  "documented long-exchange move is a capture");
            const auto legal = muse::generate_legal_moves(position);
            const auto found = std::find_if(legal.begin(), legal.end(),
                [&](const muse::Move& move) {
                    return move.from == from && move.to == to &&
                           !move.is_promotion && !move.is_en_passant;
                });
            check(found != legal.end(), "documented exchange capture is legal");
            muse::UndoState undo;
            check(muse::make_move(position, *found, undo),
                  "documented exchange capture applies");
            check(muse::is_position_legal(position),
                  "position remains legal after exchange capture");
            ++captures;
        }
        if (fixture.category.starts_with("long_exchange_")) {
            const auto expected = static_cast<std::size_t>(
                fixture.category.back() - '0');
            check(captures == expected && expected >= 3 && expected <= 6,
                  "long-exchange fixture matches its stratified capture length");
        } else {
            check(captures == 2,
                  "short-exchange control has two capture plies");
        }
    }


    // Independent held-out corpus: validate the pre-registered capture lines
    // without consulting any bounded-QS outcomes.
    std::size_t heldout_white = 0;
    std::size_t heldout_black = 0;
    for (std::size_t i = 0; i < muse::heldout_exchange_fixtures.size(); ++i) {
        const auto& fixture = muse::heldout_exchange_fixtures[i];
        for (std::size_t j = i + 1; j < muse::heldout_exchange_fixtures.size(); ++j) {
            check(fixture.id != muse::heldout_exchange_fixtures[j].id,
                  "held-out fixture IDs are unique");
            check(fen_position_key(fixture.fen) !=
                      fen_position_key(muse::heldout_exchange_fixtures[j].fen),
                  "held-out fixture roots are unique");
        }
        muse::Position position{};
        check(muse::parse_fen(std::string(fixture.fen), position),
              "held-out fixture FEN parses");
        check(muse::is_position_legal(position),
              "held-out fixture root is legal");
        if (position.side_to_move == muse::Color::white) ++heldout_white;
        else ++heldout_black;

        std::istringstream line{std::string(fixture.exchange_line)};
        std::string uci;
        std::size_t captures = 0;
        while (line >> uci) {
            check(uci.size() == 4, "held-out move has coordinate notation");
            const auto square = [](char file, char rank) -> muse::Square {
                return static_cast<muse::Square>((rank - '1') * 8 + (file - 'a'));
            };
            const muse::Square from = square(uci[0], uci[1]);
            const muse::Square to = square(uci[2], uci[3]);
            check(from < 64 && to < 64, "held-out move squares are in range");
            check(!muse::in_check(position, position.side_to_move),
                  "held-out exchange ply begins outside check");
            if (muse::piece_at(position, to) == muse::Piece::none) {
                std::cerr << "Held-out fixture " << fixture.id
                          << " expected capture at " << uci
                          << " but target square is empty\\n";
                check(false, "held-out exchange move is a capture");
            }
            const auto legal = muse::generate_legal_moves(position);
            const auto found = std::find_if(legal.begin(), legal.end(),
                [&](const muse::Move& move) {
                    return move.from == from && move.to == to &&
                           !move.is_promotion && !move.is_en_passant;
                });
            check(found != legal.end(), "held-out exchange move is legal");
            muse::UndoState undo;
            check(muse::make_move(position, *found, undo),
                  "held-out exchange move applies");
            check(muse::is_position_legal(position),
                  "held-out position remains legal after capture");
            ++captures;
        }
        if (fixture.category.starts_with("heldout_exchange_")) {
            const auto expected = static_cast<std::size_t>(
                fixture.category.back() - '0');
            check(captures == expected && expected >= 3 && expected <= 6,
                  "held-out fixture has its registered 3-6 capture length");
        } else {
            check(fixture.category == "heldout_control" && captures == 2,
                  "held-out short control has exactly two captures");
        }
    }
    check(muse::heldout_exchange_fixtures.size() == 10 &&
              heldout_white > 0 && heldout_black > 0,
          "held-out corpus has ten unique roots and both sides to move");

    for (const auto& fixture : fixtures) {
        const char* fen = fixture.fen.data();
        muse::Position baseline_position{};
        check(muse::parse_fen(fen, baseline_position), "tactical fixture reparses");
        const muse::Position original = baseline_position;
        muse::Position qs_position = baseline_position;

        muse::SearchLimits baseline_limits;
        baseline_limits.quiescence_search = false;
        baseline_limits.max_depth = 2;
        baseline_limits.node_limit = 5'000;
        muse::SearchLimits qs_limits = baseline_limits;
        qs_limits.quiescence_search = true;
        qs_limits.quiescence_max_noncheck_plies = 0;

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
