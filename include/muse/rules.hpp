#pragma once
#include "muse/position.hpp"
#include <string>
#include <vector>

namespace muse {
struct UndoState { Position previous; };
[[nodiscard]] Piece piece_at(const Position&, Square) noexcept;
[[nodiscard]] bool is_square_attacked(const Position&, Square, Color) noexcept;
[[nodiscard]] bool in_check(const Position&, Color) noexcept;
[[nodiscard]] std::vector<Move> generate_pseudo_legal_moves(const Position&);
[[nodiscard]] bool make_move(Position&, const Move&, UndoState&);
void unmake_move(Position&, const UndoState&) noexcept;
[[nodiscard]] std::vector<Move> generate_legal_moves(Position&);
[[nodiscard]] std::uint64_t perft(Position&, int depth);
[[nodiscard]] bool parse_fen(const std::string&, Position&);
[[nodiscard]] std::string to_fen(const Position&);
}
