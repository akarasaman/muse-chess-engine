#pragma once

#include "muse/position.hpp"

#include <array>

namespace muse {

// Counts are indexed by Color (white=0, black=1).
// passed_pawn_advance is the sum of rank indices advanced from each pawn's
// home rank: White rank - 1, Black 6 - rank. It includes passed pawns only.
struct PawnStructureFeatures {
    std::array<int, 2> isolated_pawns{};
    std::array<int, 2> doubled_pawns{};
    std::array<int, 2> passed_pawns{};
    std::array<int, 2> supported_pawns{};
    std::array<int, 2> passed_pawn_advance{};

    friend constexpr bool operator==(const PawnStructureFeatures&,
                                     const PawnStructureFeatures&) = default;
};

// Pure feature extraction. No scores or position repair are performed.
// Position preconditions are the same as the engine's other bitboard routines.
[[nodiscard]] PawnStructureFeatures
extract_pawn_structure_features(const Position& position) noexcept;

// Initial linear hypothesis in centipawns. White-positive.
[[nodiscard]] int pawn_structure_score_white(
    const PawnStructureFeatures& features) noexcept;

} // namespace muse
