#include "muse/position.hpp"

namespace muse {

Bitboard Position::occupancy(Color color) const noexcept {
    Bitboard result = 0;
    for (const Bitboard board : pieces[static_cast<std::size_t>(color)]) {
        result |= board;
    }
    return result;
}

Bitboard Position::occupancy() const noexcept {
    return occupancy(Color::white) | occupancy(Color::black);
}

Bitboard Position::pieces_of(Color color, PieceType type) const noexcept {
    return pieces[static_cast<std::size_t>(color)][static_cast<std::size_t>(type)];
}

Position starting_position() {
    Position position{};
    position.pieces[0][static_cast<std::size_t>(PieceType::pawn)] = 0x000000000000FF00ULL;
    position.pieces[0][static_cast<std::size_t>(PieceType::knight)] = 0x0000000000000042ULL;
    position.pieces[0][static_cast<std::size_t>(PieceType::bishop)] = 0x0000000000000024ULL;
    position.pieces[0][static_cast<std::size_t>(PieceType::rook)] = 0x0000000000000081ULL;
    position.pieces[0][static_cast<std::size_t>(PieceType::queen)] = 0x0000000000000008ULL;
    position.pieces[0][static_cast<std::size_t>(PieceType::king)] = 0x0000000000000010ULL;

    position.pieces[1][static_cast<std::size_t>(PieceType::pawn)] = 0x00FF000000000000ULL;
    position.pieces[1][static_cast<std::size_t>(PieceType::knight)] = 0x4200000000000000ULL;
    position.pieces[1][static_cast<std::size_t>(PieceType::bishop)] = 0x2400000000000000ULL;
    position.pieces[1][static_cast<std::size_t>(PieceType::rook)] = 0x8100000000000000ULL;
    position.pieces[1][static_cast<std::size_t>(PieceType::queen)] = 0x0800000000000000ULL;
    position.pieces[1][static_cast<std::size_t>(PieceType::king)] = 0x1000000000000000ULL;

    position.side_to_move = Color::white;
    position.castling = {true, true, true, true};
    position.en_passant_square = no_square;
    position.halfmove_clock = 0;
    position.fullmove_number = 1;
    return position;
}

} // namespace muse
