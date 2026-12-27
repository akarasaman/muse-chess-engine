#pragma once

#include "muse/tactical_fixtures.hpp"

#include <array>

namespace muse {

// Frozen stress corpus. Each exchange line is replayed as legal captures by
// the structural test. Two six-ply lines are color/board mirrored.
inline constexpr std::array<TacticalFixture, 4> long_exchange_fixtures{{
    {"long_exchange_white_6", "long_exchange_6",
     "7k/6b1/8/5n2/R2q3r/5N2/8/1K1Q4 w - - 0 1",
     "Six-ply non-check chain: Rxd4, Rxd4, Qxd4, Bxd4, Nxd4, Nxd4.",
     "a4d4 h4d4 d1d4 g7d4 f3d4 f5d4"},
    {"long_exchange_black_6", "long_exchange_6",
     "4q1k1/8/2n5/R3Q2r/2N5/8/1B6/K7 b - - 0 1",
     "Mirrored six-ply non-check capture chain on e5.",
     "h5e5 a5e5 e8e5 b2e5 c6e5 c4e5"},
    {"exchange_control_white_2", "exchange_control",
     "7k/6b1/8/8/R2q3r/8/8/1K6 w - - 0 1",
     "Short control: rook captures the queen and is recaptured; no further recapture remains.",
     "a4d4 h4d4"},
    {"exchange_control_black_2", "exchange_control",
     "4q1k1/8/8/R3Q2r/8/8/8/K7 b - - 0 1",
     "Mirrored short control with only the initial capture and recapture.",
     "h5e5 a5e5"}
}};

} // namespace muse
