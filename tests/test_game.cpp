#include "muse/game.hpp"

#include <cstdlib>
#include <iostream>
#include <optional>
#include <vector>

namespace {

void check(bool condition, const char* message) {
    if (!condition) {
        std::cerr << "FAIL: " << message << '\n';
        std::exit(EXIT_FAILURE);
    }
}

muse::Move find_move(muse::Position& position, muse::Square from, muse::Square to) {
    for (const auto& move : muse::generate_legal_moves(position)) {
        if (move.from == from && move.to == to) return move;
    }
    check(false, "expected legal move exists");
    return {};
}

void play(muse::Position& position, muse::GameHistory& history,
          muse::Square from, muse::Square to) {
    const auto move = find_move(position, from, to);
    muse::UndoState undo;
    check(muse::make_move(position, move, undo), "selected legal move applies");
    history.record(position);
}

} // namespace

int main() {
    using namespace muse;

    auto start = starting_position();
    GameHistory history(start);
    check(!adjudicate_game(start, history).terminal(), "initial position is ongoing");

    // Two complete knight-return cycles produce the initial position for the third time.
    play(start, history, 6, 21);  // Ng1-f3
    play(start, history, 62, 45); // Ng8-f6
    play(start, history, 21, 6);  // Nf3-g1
    play(start, history, 45, 62); // Nf6-g8
    play(start, history, 6, 21);
    play(start, history, 62, 45);
    play(start, history, 21, 6);
    play(start, history, 45, 62);
    check(history.occurrences(start) == 3, "initial position counted three times");
    const auto initial_occurrence_plies = history.matching_plies(start);
    check(initial_occurrence_plies == std::vector<std::size_t>({0, 4, 8}),
          "repetition audit indices identify initial and both return plies");
    check(history.cycle_length(start) == std::optional<std::size_t>(4),
          "latest repeated occurrence has the expected four-ply cycle length");
    check(adjudicate_game(start, history).reason == GameEndReason::threefold_repetition,
          "third occurrence is adjudicated as a draw");

    // Repetition identity ignores clocks, but includes side, castling, and en-passant state.
    Position clock_variant = start;
    clock_variant.halfmove_clock = 77;
    clock_variant.fullmove_number = 42;
    check(history.occurrences(clock_variant) == 3, "move counters are ignored for repetition");
    Position side_variant = start;
    side_variant.side_to_move = Color::black;
    check(history.occurrences(side_variant) == 0, "side to move is part of repetition identity");
    Position castle_variant = start;
    castle_variant.castling.white_king_side = false;
    check(history.occurrences(castle_variant) == 0, "castling rights are part of repetition identity");
    Position ep_variant = start;
    ep_variant.en_passant_square = 20;
    check(history.occurrences(ep_variant) == 0, "en-passant state is part of repetition identity");

    Position fifty;
    check(parse_fen("7k/8/8/8/8/8/8/R6K w - - 100 51", fifty),
          "50-move threshold FEN parses");
    GameHistory fifty_history(fifty);
    check(adjudicate_game(fifty, fifty_history).reason == GameEndReason::fifty_move_rule,
          "100 halfmoves trigger the experimental 50-move adjudication");
    fifty.halfmove_clock = 99;
    GameHistory before_fifty(fifty);
    check(!adjudicate_game(fifty, before_fifty).terminal(),
          "99 halfmoves do not trigger the 50-move adjudication");

    Position bare_kings;
    check(parse_fen("7k/8/8/8/8/8/8/7K w - - 0 1", bare_kings),
          "bare-kings FEN parses");
    GameHistory bare_history(bare_kings);
    check(adjudicate_game(bare_kings, bare_history).reason ==
              GameEndReason::insufficient_material,
          "bare kings are insufficient material");

    Position bishop_vs_king;
    check(parse_fen("7k/8/8/8/8/8/8/6BK w - - 0 1", bishop_vs_king),
          "bishop versus king FEN parses");
    GameHistory bishop_history(bishop_vs_king);
    check(adjudicate_game(bishop_vs_king, bishop_history).reason ==
              GameEndReason::insufficient_material,
          "single bishop versus king is insufficient material");

    Position knight_vs_king;
    check(parse_fen("7k/8/8/8/8/8/8/6NK w - - 0 1", knight_vs_king),
          "knight versus king FEN parses");
    GameHistory knight_history(knight_vs_king);
    check(adjudicate_game(knight_vs_king, knight_history).reason ==
              GameEndReason::insufficient_material,
          "single knight versus king is insufficient material");

    Position material_position;
    check(parse_fen("7k/8/8/8/8/8/8/5N1K w - - 0 1", material_position),
          "single knight position parses");
    GameHistory material_history(material_position);
    check(adjudicate_game(material_position, material_history, true).reason ==
              GameEndReason::insufficient_material,
          "insufficient material takes precedence over ply limit");

    Position ply_position;
    check(parse_fen("7k/8/8/8/8/8/8/R6K w - - 0 1", ply_position),
          "rook ending FEN parses");
    GameHistory ply_history(ply_position);
    check(adjudicate_game(ply_position, ply_history, true).reason == GameEndReason::ply_limit,
          "ply cap is reported distinctly");
    check(!adjudicate_game(ply_position, ply_history).terminal(),
          "nonterminal position remains ongoing below ply cap");

    Position mate;
    check(parse_fen("7k/6Q1/5K2/8/8/8/8/8 b - - 100 51", mate),
          "checkmate at threshold FEN parses");
    GameHistory mate_history(mate);
    const auto mate_result = adjudicate_game(mate, mate_history);
    check(mate_result.reason == GameEndReason::checkmate &&
              mate_result.winner == Color::white,
          "checkmate takes precedence over draw thresholds and records winner");

    Position stalemate;
    check(parse_fen("7k/5Q2/5K2/8/8/8/8/8 b - - 100 51", stalemate),
          "stalemate at threshold FEN parses");
    GameHistory stalemate_history(stalemate);
    check(adjudicate_game(stalemate, stalemate_history).reason == GameEndReason::stalemate,
          "stalemate takes precedence over draw thresholds");

    std::cout << "Game adjudication tests passed\n";
    return EXIT_SUCCESS;
}
