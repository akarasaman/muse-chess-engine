#pragma once

#include <array>
#include <cstdint>
#include <optional>

namespace muse {

using Bitboard = std::uint64_t;
using Square = std::uint8_t;
constexpr Square no_square = 64;

enum class Color : std::uint8_t { white = 0, black = 1 };
enum class PieceType : std::uint8_t {
    pawn = 0, knight = 1, bishop = 2, rook = 3, queen = 4, king = 5
};

enum class Piece : std::uint8_t {
    none = 0,
    white_pawn, white_knight, white_bishop, white_rook, white_queen, white_king,
    black_pawn, black_knight, black_bishop, black_rook, black_queen, black_king
};

constexpr Color opposite(Color color) noexcept {
    return color == Color::white ? Color::black : Color::white;
}

constexpr Bitboard square_bb(Square square) noexcept {
    return square < 64 ? (Bitboard{1} << square) : Bitboard{0};
}

constexpr int file_of(Square square) noexcept { return static_cast<int>(square % 8); }
constexpr int rank_of(Square square) noexcept { return static_cast<int>(square / 8); }

struct Move {
    Square from{no_square};
    Square to{no_square};
    PieceType promotion{PieceType::queen};
    bool is_promotion{false};
    bool is_en_passant{false};
    bool is_castling{false};

    friend constexpr bool operator==(const Move&, const Move&) = default;
};

struct CastlingRights {
    bool white_king_side{false};
    bool white_queen_side{false};
    bool black_king_side{false};
    bool black_queen_side{false};

    friend constexpr bool operator==(const CastlingRights&, const CastlingRights&) = default;
};

} // namespace muse
