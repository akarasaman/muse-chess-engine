#include "muse/evaluation.hpp"
#include "muse/pawn_structure.hpp"
#include "muse/rules.hpp"

#include <cstdlib>
#include <iostream>
#include <string>

namespace {
using namespace muse;

void check(bool condition, const std::string& message) {
    if (!condition) {
        std::cerr << "FAIL: " << message << '\n';
        std::exit(EXIT_FAILURE);
    }
}

Position fen(const std::string& value) {
    Position position{};
    check(parse_fen(value, position), "FEN parses: " + value);
    return position;
}

void material_tests() {
    MaterialEvaluator evaluator;
    const auto start = starting_position();
    check(evaluator.evaluate(start) == 0, "starting material is balanced");

    auto queen_up = fen("4k3/8/8/8/8/8/3Q4/K7 w - - 0 1");
    const auto white_breakdown = evaluate_breakdown(queen_up);
    check(white_breakdown.material == 900, "queen material is 900 centipawns");
    check(white_breakdown.total_white() == 900, "breakdown total is White-positive");
    check(evaluator.evaluate(queen_up) == 900, "White-to-move score is +900");

    queen_up.side_to_move = Color::black;
    const auto black_breakdown = evaluate_breakdown(queen_up);
    check(black_breakdown.material == 900,
          "breakdown remains White-positive when Black is to move");
    check(evaluator.evaluate(queen_up) == -900, "Black-to-move score is -900");

    auto rook_and_minor = fen("4k3/8/8/8/8/8/3B1N2/K6R w - - 0 1");
    check(evaluator.evaluate(rook_and_minor) == 1150,
          "bishop, knight, and rook material sum correctly");
}

void phase_tests() {
    check(game_phase_units(starting_position()) == max_game_phase_units,
          "starting position is full middle-game phase");

    auto bare_kings = fen("4k3/8/8/8/8/8/8/K7 w - - 0 1");
    check(game_phase_units(bare_kings) == 0, "bare kings are pure endgame phase");

    auto queen_only = fen("4k3/8/8/8/8/8/3Q4/K7 w - - 0 1");
    check(game_phase_units(queen_only) == 4, "one queen contributes four phase units");

    auto rook_pair = fen("4k2r/8/8/8/8/8/8/R6K w - - 0 1");
    check(game_phase_units(rook_pair) == 4, "two rooks contribute four phase units");

    auto minor_pair = fen("4k3/8/8/8/8/8/3BN3/K7 w - - 0 1");
    check(game_phase_units(minor_pair) == 2, "bishop and knight contribute two phase units");

    auto promoted_material = fen("q2qk2q/8/8/8/8/8/Q2Q3Q/3QK2Q w - - 0 1");
    check(game_phase_units(promoted_material) == max_game_phase_units,
          "promoted material is clamped to the initial phase maximum");

    queen_only.side_to_move = Color::black;
    check(game_phase_units(queen_only) == 4,
          "game phase is independent of side to move");
}

void pawn_score_tests() {
    PawnStructureFeatures features{};
    features.isolated_pawns[0] = 1;
    check(pawn_structure_score_white(features) == -8,
          "one White isolated pawn is penalized by 8 cp");

    features = {};
    features.doubled_pawns[0] = 1;
    check(pawn_structure_score_white(features) == -6,
          "one excess White doubled pawn is penalized by 6 cp");

    features = {};
    features.passed_pawns[0] = 1;
    check(pawn_structure_score_white(features) == 6,
          "one White passed pawn receives 6 cp");

    features = {};
    features.passed_pawn_advance[0] = 3;
    check(pawn_structure_score_white(features) == 6,
          "three ranks of passed-pawn advancement receive 6 cp");

    features = {};
    features.supported_pawns[0] = 1;
    check(pawn_structure_score_white(features) == 2,
          "one supported White pawn receives 2 cp");

    features = {};
    features.isolated_pawns[0] = 2;
    features.isolated_pawns[1] = 1;
    check(pawn_structure_score_white(features) == -8,
          "feature scoring uses White-minus-Black differences");

    features = {};
    features.passed_pawns[0] = 1;
    check(pawn_structure_score_white(features) ==
          -pawn_structure_score_white(PawnStructureFeatures{{}, {}, {0, 1}, {}, {}}),
          "passed-pawn score changes sign under color swap");

    const auto passer = fen("7k/8/8/4P3/8/8/8/7K w - - 0 1");
    const auto breakdown = evaluate_breakdown(passer);
    check(breakdown.pawn_structure == 4,
          "e5 passer gains 6 cp plus 3 ranks at 2 cp each, offset by 8 cp isolation penalty");

    MaterialPawnEvaluator combined;
    check(combined.evaluate(passer) == 104,
          "combined evaluator adds the net pawn score, including isolation penalty, to material");
    auto black_to_move = passer;
    black_to_move.side_to_move = Color::black;
    check(combined.evaluate(black_to_move) == -104,
          "combined evaluator flips once for side to move");

    MaterialEvaluator baseline;
    check(baseline.evaluate(passer) == 100,
          "original material-only evaluator remains unchanged");
}

void breakdown_tests() {
    const auto start = starting_position();
    const auto breakdown = evaluate_breakdown(start);
    check(breakdown.material == 0, "initial material term is zero");
    check(breakdown.pawn_structure == 0, "initial pawn term is zero");
    check(breakdown.piece_activity == 0, "unimplemented activity term is explicitly zero");
    check(breakdown.king_safety == 0, "unimplemented king term is explicitly zero");
    check(breakdown.total_white() == 0, "initial total is zero");
    check(breakdown.game_phase_units == 24, "breakdown includes game phase");
}
}

int main() {
    material_tests();
    phase_tests();
    pawn_score_tests();
    breakdown_tests();
    std::cout << "Evaluation foundation tests passed\n";
    return EXIT_SUCCESS;
}
