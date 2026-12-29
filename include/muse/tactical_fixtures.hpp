#pragma once

#include <array>
#include <string_view>

namespace muse {

struct TacticalFixture {
    std::string_view id;
    std::string_view category;
    std::string_view fen;
    std::string_view rationale;
    std::string_view exchange_line{};
};

// Frozen 32-position corpus: 24 tactical fixtures across eight motifs,
// plus eight quiet controls. Motif-specific move/attack checks live in
// tests/test_tactical.cpp; this table is shared by the CLI and tests.
inline constexpr std::array<TacticalFixture, 32> tactical_fixtures{{
    {"capture_recapture", "capture_recapture",
     "r6k/q7/8/8/8/8/R7/7K w - - 0 1",
     "White rook captures the queen on a7; Black rook on a8 can recapture."},
    {"hanging_major_piece", "hanging_piece",
     "7k/q7/8/8/8/8/R7/7K w - - 0 1",
     "Black queen on a7 is attacked by the rook on a2 and is undefended."},
    {"en_passant", "en_passant",
     "4k3/8/8/3pP3/8/8/8/4K3 w - d6 0 1",
     "White e5 pawn has the legal en-passant capture e5xd6."},
    {"quiet_promotion", "promotion",
     "7k/P7/8/8/8/8/8/7K b - - 0 1",
     "After a quiet Black king move, White can promote the a7 pawn."},
    {"capture_promotion", "promotion",
     "1r5k/P7/8/8/8/8/8/7K b - - 0 1",
     "After a quiet Black king move, White can capture the rook while promoting."},
    {"in_check_evasion", "in_check_evasion",
     "8/8/8/8/3Q4/8/8/k1K5 b - - 0 1",
     "Black is checked along the d4-a1 diagonal and has a quiet king evasion."},
    {"mate_boundary", "mate_boundary",
     "7k/8/5KQ1/8/8/8/8/8 w - - 0 1",
     "White has a legal mate-in-one candidate; the root is not terminal."},
    {"quiet_control_01", "quiet_control",
     "4k3/8/8/8/8/8/4P3/4K3 w - - 0 1",
     "Quiet king-and-pawn control position, White to move."},

    {"capture_recapture_b_file", "capture_recapture",
     "1r5k/1q6/8/8/8/8/1R6/K7 w - - 0 1",
     "White rook b2 can capture the queen on b7; Black rook b8 can recapture."},
    {"capture_recapture_c_file", "capture_recapture",
     "2r4k/2q5/8/8/8/8/2R5/7K w - - 0 1",
     "White rook c2 can capture the queen on c7; Black rook c8 can recapture."},

    {"hanging_major_piece_h_file", "hanging_piece",
     "k7/7q/8/8/8/8/7R/K7 w - - 0 1",
     "White rook h2 attacks the undefended queen on h7."},
    {"hanging_major_piece_h3", "hanging_piece",
     "7k/8/8/8/8/7q/8/K6R w - - 0 1",
     "White rook h1 attacks the queen on h3 along the open h-file."},
    {"hanging_major_piece_a4", "hanging_piece",
     "k7/8/8/8/q7/8/8/R6K w - - 0 1",
     "White rook a1 attacks the queen on a4 along the open a-file."},

    {"fork_knight_c3", "fork",
     "7k/8/8/3q4/4r3/2N5/8/K7 w - - 0 1",
     "White knight c3 simultaneously attacks the queen on d5 and rook on e4."},
    {"fork_knight_f3", "fork",
     "7k/8/8/6r1/7q/5N2/8/K7 w - - 0 1",
     "White knight f3 attacks the rook on g5 and queen on h4."},
    {"fork_knight_b4", "fork",
     "7k/8/2r5/3q4/1N6/8/8/K7 w - - 0 1",
     "White knight b4 attacks the queen on d5 and rook on c7."},
    {"fork_knight_d4", "fork",
     "7k/8/8/5q2/3N4/5r2/8/K7 w - - 0 1",
     "White knight d4 attacks the queen on f5 and rook on f3."},

    {"pin_bishop_g5", "pin",
     "8/4k3/5n2/6B1/8/8/8/K7 w - - 0 1",
     "White bishop g5 pins the knight f6 to the black king e7."},
    {"pin_bishop_c4", "pin",
     "8/8/4k3/3n4/2B5/8/8/K7 w - - 0 1",
     "White bishop c4 pins the knight d5 to the black king e6."},
    {"pin_rook_e1", "pin",
     "4k3/8/4n3/8/8/8/8/K3R3 w - - 0 1",
     "White rook e1 pins the knight e6 to the black king e8."},
    {"pin_bishop_f4", "pin",
     "8/8/3k4/4n3/5B2/8/8/K7 w - - 0 1",
     "White bishop f4 pins the knight e5 to the black king d6."},

    {"en_passant_black_d3", "en_passant",
     "4k3/8/8/8/3Pp3/8/8/4K3 b - d3 0 1",
     "Black pawn e4 can capture the just-advanced white pawn en passant on d3."},
    {"en_passant_black_c3", "en_passant",
     "4k3/8/8/8/2pP4/8/8/4K3 b - d3 0 1",
     "Black pawn c4 can capture the just-advanced white pawn en passant on d3."},

    {"promotion_white_direct", "promotion",
     "7k/P7/8/8/8/8/8/7K w - - 0 1",
     "White to move has a direct quiet promotion from a7."},
    {"promotion_black_direct", "promotion",
     "7k/8/8/8/8/8/p7/7K b - - 0 1",
     "Black to move has a direct quiet promotion from a2."},

    {"quiet_control_02", "quiet_control",
     "7k/8/8/8/8/8/4P3/4K3 b - - 0 1",
     "Quiet king-and-pawn control position, Black to move."},
    {"quiet_control_03", "quiet_control",
     "4k3/8/8/8/8/8/3P4/4K3 w - - 0 1",
     "Quiet central-pawn control position, White to move."},
    {"quiet_control_04", "quiet_control",
     "4k3/8/8/8/8/8/3P4/4K3 b - - 0 1",
     "Quiet central-pawn control position, Black to move."},
    {"quiet_control_05", "quiet_control",
     "7k/8/8/8/8/8/2N5/K7 w - - 0 1",
     "Quiet knight-and-king control position, White to move."},
    {"quiet_control_06", "quiet_control",
     "7k/8/8/8/8/8/2N5/K7 b - - 0 1",
     "Quiet knight-and-king control position, Black to move."},
    {"quiet_control_07", "quiet_control",
     "4k3/8/8/8/8/8/2B5/4K3 w - - 0 1",
     "Quiet bishop-and-king control position, White to move."},
    {"quiet_control_08", "quiet_control",
     "4k3/8/8/8/8/8/2B5/4K3 b - - 0 1",
     "Quiet bishop-and-king control position, Black to move."}
}};

} // namespace muse
