#pragma once

#include "muse/types.hpp"

namespace muse {

struct Position {
    // Indexed by Color (white=0, black=1) and PieceType (pawn=0 ... king=5).
    std::array<std::array<Bitboard, 6>, 2> pieces{};
    Color side_to_move{Color::white};
    CastlingRights castling{};
    Square en_passant_square{no_square};
    std::uint16_t halfmove_clock{0};
    std::uint16_t fullmove_number{1};

    [[nodiscard]] Bitboard occupancy(Color color) const noexcept;
    [[nodiscard]] Bitboard occupancy() const noexcept;
    [[nodiscard]] Bitboard pieces_of(Color color, PieceType type) const noexcept;

    friend bool operator==(const Position&, const Position&) = default;
};

[[nodiscard]] Position starting_position();

} // namespace muse
