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
// The halfmove clock resets on pawn moves/captures; otherwise it saturates at UINT16_MAX.
// The fullmove number increments after Black's move and saturates at UINT16_MAX, so the
// true count is no longer represented after either clock reaches that limit.
[[nodiscard]] bool make_move(Position&, const Move&, UndoState&);
void unmake_move(Position&, const UndoState&) noexcept;
[[nodiscard]] std::vector<Move> generate_legal_moves(Position&);
[[nodiscard]] std::uint64_t perft(Position&, int depth);

// Checks only these Position consistency conditions:
//   * exactly one king of each color;
//   * no two piece bitboards overlap;
//   * the side that just moved (opposite side_to_move) is not in check.
// The side to move is allowed to be in check. This does NOT validate pawn placement,
// castling/en-passant metadata, clock fields, material-count reachability, enum invariants,
// or whether the position can arise from a legal game. It is not a complete chess-legality
// test or a historical-reachability proof. The name is retained for API compatibility.
[[nodiscard]] bool is_position_legal(const Position&) noexcept;

// Parses FEN syntax and performs the parser's structural checks (board dimensions,
// king count/non-adjacency, pawn back-rank exclusion, castling-piece consistency,
// en-passant field consistency, and clock bounds). Success does NOT guarantee that the
// side that just moved was not in check, that material counts are reachable, or that the
// position arose from a legal game. Call is_position_legal() as an additional minimal
// consistency check when that check is required; neither function proves reachability.
[[nodiscard]] bool parse_fen(const std::string&, Position&);
[[nodiscard]] std::string to_fen(const Position&);
}
