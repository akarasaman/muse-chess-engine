#pragma once

#include <array>
#include <string_view>

namespace muse {

struct TacticalFixture {
    std::string_view id;
    std::string_view category;
    std::string_view fen;
    std::string_view rationale;
};

// The initial audited fixtures are centralized here so the CLI and tests
// cannot silently drift apart. Phase 2F-D expands this frozen corpus to 32.
inline constexpr std::array<TacticalFixture, 8> tactical_fixtures{{
    {"capture_recapture", "capture_recapture",
     "r6k/q7/8/8/8/8/R7/7K w - - 0 1",
     "White rook captures the queen on a7; Black rook on a8 can recapture."},
    {"hanging_major_piece", "hanging_piece",
     "7k/q7/8/8/8/8/R7/7K w - - 0 1",
     "Black queen on a7 is attacked by the rook on a2 and is undefended."},
    {"en_passant", "en_passant",
     "4k3/8/8/3pP3/8/8/8/4K3 w - d6 0 1",
     "White e5 pawn has the legal en-passant capture e5xd6."},
    {"quiet_promotion", "quiet_promotion",
     "7k/P7/8/8/8/8/8/7K b - - 0 1",
     "After a quiet Black king move, White can promote the a7 pawn."},
    {"capture_promotion", "capture_promotion",
     "1r5k/P7/8/8/8/8/8/7K b - - 0 1",
     "After a quiet Black king move, White can capture the rook while promoting."},
    {"in_check_evasion", "in_check_quiet_evasion",
     "8/8/8/8/3Q4/8/8/k1K5 b - - 0 1",
     "Black is checked along the d4-a1 diagonal and has a quiet king evasion."},
    {"mate_boundary", "mate_boundary",
     "7k/8/5KQ1/8/8/8/8/8 w - - 0 1",
     "White has a legal mate-in-one candidate; the root is not terminal."},
    {"quiet_control", "quiet_control",
     "4k3/8/8/8/8/8/4P3/4K3 w - - 0 1",
     "Sparse non-check control position with ordinary legal moves."}
}};

} // namespace muse
