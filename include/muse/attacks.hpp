#pragma once
#include "muse/position.hpp"
#include <array>
#include <cstdint>
namespace muse {
// Geometric attacks, not legal moves. Pinned pieces still attack squares.
// Preconditions: piece bitboards do not overlap; enum values are valid.
struct AttackMap {
    std::array<Bitboard, 2> by_color{};
    std::array<std::array<Bitboard, 6>, 2> by_piece_type{};
    std::array<std::array<std::uint8_t, 64>, 2> count{};
    [[nodiscard]] bool is_attacked(Color color, Square square) const noexcept;
    [[nodiscard]] std::uint8_t attackers(Color color, Square square) const noexcept;
};
[[nodiscard]] Bitboard attacks_from(const Position& position, Square square) noexcept;
[[nodiscard]] AttackMap generate_attack_map(const Position& position) noexcept;
} // namespace muse
