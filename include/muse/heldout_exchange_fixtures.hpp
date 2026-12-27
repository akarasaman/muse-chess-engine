#pragma once

#include "muse/tactical_fixtures.hpp"

#include <array>

namespace muse {

// Independent held-out corpus. These positions use different piece sets and
// exchange geometry from the Phase 2F-F2 tuning corpus. Freeze before running
// any bounded-QS comparison; do not select or edit fixtures from cap outcomes.
inline constexpr std::array<TacticalFixture, 10> heldout_exchange_fixtures{{
    {"heldout_rook_queen_bishop_6", "heldout_exchange_6",
     "7k/1b6/8/2N3n1/R3p2r/8/8/K3Q3 w - - 0 1",
     "Six-ply non-check chain on e4: Rxe4, Rxe4, Qxe4, Bxe4, Nxe4, Nxe4.",
     "a4e4 h4e4 e1e4 b7e4 c5e4 g5e4"},
    {"heldout_rook_queen_bishop_5", "heldout_exchange_5",
     "7k/1b6/8/2N3n1/4R2r/8/8/K3Q3 b - - 0 1",
     "Five remaining captures after White's initial rook capture.",
     "h4e4 e1e4 b7e4 c5e4 g5e4"},
    {"heldout_rook_queen_bishop_4", "heldout_exchange_4",
     "7k/1b6/8/2N3n1/4r3/8/8/K3Q3 w - - 0 2",
     "Four remaining captures after Black's rook recapture.",
     "e1e4 b7e4 c5e4 g5e4"},
    {"heldout_rook_queen_bishop_3", "heldout_exchange_3",
     "7k/1b6/8/2N3n1/4Q3/8/8/K7 b - - 0 2",
     "Three remaining captures after White's queen recaptures.",
     "b7e4 c5e4 g5e4"},

    {"heldout_bishop_pawn_rook_6", "heldout_exchange_6",
     "6bk/8/4pn2/3p4/2B2N2/8/8/K2R4 w - - 0 1",
     "Six-ply non-check chain on d5: Bxd5, exd5, Rxd5, Bxd5, Nxd5, Nxd5.",
     "c4d5 e6d5 d1d5 g8d5 f4d5 f6d5"},
    {"heldout_bishop_pawn_rook_5", "heldout_exchange_5",
     "6bk/8/4pn2/3B4/5N2/8/8/K2R4 b - - 0 1",
     "Five remaining captures after White's initial bishop capture.",
     "e6d5 d1d5 g8d5 f4d5 f6d5"},
    {"heldout_bishop_pawn_rook_4", "heldout_exchange_4",
     "6bk/8/5n2/3p4/5N2/8/8/K2R4 w - - 0 2",
     "Four remaining captures after Black's pawn recapture.",
     "d1d5 g8d5 f4d5 f6d5"},
    {"heldout_bishop_pawn_rook_3", "heldout_exchange_3",
     "6bk/8/5n2/3R4/5N2/8/8/K7 b - - 0 2",
     "Three remaining captures after White's rook recaptures.",
     "g8d5 f4d5 f6d5"},

    {"heldout_control_white_2", "heldout_control",
     "7k/8/8/8/R3q2r/8/8/K7 w - - 0 1",
     "Short control: White rook takes the queen and Black rook recaptures; no further attacker remains.",
     "a4e4 h4e4"},
    {"heldout_control_black_2", "heldout_control",
     "6k1/8/8/8/r3Q2R/8/8/6K1 b - - 0 1",
     "Color-reversed short control: Black rook takes the queen and White rook recaptures.",
     "a4e4 h4e4"}
}};

} // namespace muse
