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
// Internal transition primitive. Precondition: m was generated for this exact position
// by generate_pseudo_legal_moves(). This does not validate arbitrary/untrusted Move values
// or enforce king safety. Callers requiring chess legality must use generate_legal_moves().
[[nodiscard]] bool make_move(Position&, const Move&, UndoState&);
void unmake_move(Position&, const UndoState&) noexcept;
[[nodiscard]] std::vector<Move> generate_legal_moves(Position&);
[[nodiscard]] std::uint64_t perft(Position&, int depth);
// Minimal standard-position consistency check; this does not prove historical reachability.
[[nodiscard]] bool is_position_legal(const Position&) noexcept;
[[nodiscard]] bool parse_fen(const std::string&, Position&);
[[nodiscard]] std::string to_fen(const Position&);
}
