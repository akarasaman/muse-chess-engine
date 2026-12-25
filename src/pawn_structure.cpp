#include "muse/pawn_structure.hpp"

#include <bit>
#include <cstddef>

namespace muse {
namespace {

constexpr Bitboard file_mask(int file) noexcept {
    Bitboard mask = 0;
    for (int rank = 0; rank < 8; ++rank) {
        mask |= square_bb(static_cast<Square>(rank * 8 + file));
    }
    return mask;
}

Bitboard pawn_attacks(Bitboard pawns, Color color) noexcept {
    Bitboard attacks = 0;
    while (pawns != 0) {
        const Square square = static_cast<Square>(std::countr_zero(pawns));
        pawns &= pawns - 1;
        const int file = file_of(square);
        const int rank = rank_of(square);
        const int next_rank = rank + (color == Color::white ? 1 : -1);
        if (next_rank < 0 || next_rank >= 8) {
            continue;
        }
        if (file > 0) {
            attacks |= square_bb(static_cast<Square>(next_rank * 8 + file - 1));
        }
        if (file < 7) {
            attacks |= square_bb(static_cast<Square>(next_rank * 8 + file + 1));
        }
    }
    return attacks;
}

bool is_passed_pawn(Square square, Bitboard enemy_pawns, Color color) noexcept {
    const int file = file_of(square);
    const int rank = rank_of(square);
    const int direction = color == Color::white ? 1 : -1;

    for (int target_file = file - 1; target_file <= file + 1; ++target_file) {
        if (target_file < 0 || target_file >= 8) {
            continue;
        }
        for (int target_rank = rank + direction;
             target_rank >= 0 && target_rank < 8;
             target_rank += direction) {
            const Square target =
                static_cast<Square>(target_rank * 8 + target_file);
            if ((enemy_pawns & square_bb(target)) != 0) {
                return false;
            }
        }
    }
    return true;
}

} // namespace

PawnStructureFeatures
extract_pawn_structure_features(const Position& position) noexcept {
    PawnStructureFeatures features{};

    for (std::size_t color_index = 0; color_index < 2; ++color_index) {
        const Color color = static_cast<Color>(color_index);
        const Color enemy = opposite(color);
        const Bitboard own_pawns = position.pieces[color_index][0];
        const Bitboard enemy_pawns = position.pieces[static_cast<std::size_t>(enemy)][0];
        const Bitboard friendly_pawn_attacks = pawn_attacks(own_pawns, color);

        features.supported_pawns[color_index] =
            std::popcount(friendly_pawn_attacks & own_pawns);

        for (int file = 0; file < 8; ++file) {
            const int count = std::popcount(own_pawns & file_mask(file));
            if (count > 1) {
                features.doubled_pawns[color_index] += count - 1;
            }
            if (count == 0) {
                continue;
            }

            const bool has_left_neighbor =
                file > 0 && (own_pawns & file_mask(file - 1)) != 0;
            const bool has_right_neighbor =
                file < 7 && (own_pawns & file_mask(file + 1)) != 0;
            if (!has_left_neighbor && !has_right_neighbor) {
                features.isolated_pawns[color_index] += count;
            }
        }

        Bitboard remaining = own_pawns;
        while (remaining != 0) {
            const Square square = static_cast<Square>(std::countr_zero(remaining));
            remaining &= remaining - 1;
            if (is_passed_pawn(square, enemy_pawns, color)) {
                ++features.passed_pawns[color_index];
                const int rank = rank_of(square);
                features.passed_pawn_advance[color_index] +=
                    color == Color::white ? rank - 1 : 6 - rank;
            }
        }
    }

    return features;
}

int pawn_structure_score_white(const PawnStructureFeatures& features) noexcept {
    constexpr int isolated_penalty = 8;
    constexpr int doubled_penalty = 6;
    constexpr int passed_bonus = 6;
    constexpr int passed_advance_bonus = 2;
    constexpr int supported_bonus = 2;

    const int isolated_difference =
        features.isolated_pawns[0] - features.isolated_pawns[1];
    const int doubled_difference =
        features.doubled_pawns[0] - features.doubled_pawns[1];
    const int passed_difference =
        features.passed_pawns[0] - features.passed_pawns[1];
    const int advance_difference =
        features.passed_pawn_advance[0] - features.passed_pawn_advance[1];
    const int supported_difference =
        features.supported_pawns[0] - features.supported_pawns[1];

    return -isolated_penalty * isolated_difference
           -doubled_penalty * doubled_difference
           +passed_bonus * passed_difference
           +passed_advance_bonus * advance_difference
           +supported_bonus * supported_difference;
}

} // namespace muse
