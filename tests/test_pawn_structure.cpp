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

void isolation_and_doubling_tests() {
    const auto isolated = extract_pawn_structure_features(
        fen("7k/8/8/8/4P3/8/P7/7K w - - 0 1"));
    check(isolated.isolated_pawns[0] == 2, "a2 and e4 are isolated");
    check(isolated.doubled_pawns[0] == 0, "isolated example has no doubled pawns");

    const auto connected_file = extract_pawn_structure_features(
        fen("7k/8/8/8/4P3/8/3P4/7K w - - 0 1"));
    check(connected_file.isolated_pawns[0] == 0,
          "d2 and e4 are not isolated");

    const auto doubled = extract_pawn_structure_features(
        fen("7k/8/8/8/3P4/8/3P4/7K w - - 0 1"));
    check(doubled.doubled_pawns[0] == 1, "two pawns on one file count as one excess pawn");

    const auto tripled = extract_pawn_structure_features(
        fen("7k/8/8/3P4/3P4/8/3P4/7K w - - 0 1"));
    check(tripled.doubled_pawns[0] == 2, "three pawns on one file count as two excess pawns");
}

void passed_pawn_tests() {
    const auto blocked = extract_pawn_structure_features(
        fen("7k/8/3p4/4P3/8/8/8/7K w - - 0 1"));
    check(blocked.passed_pawns[0] == 0,
          "enemy pawn ahead on adjacent file prevents a passer");

    const auto passed = extract_pawn_structure_features(
        fen("7k/8/8/4P3/2p5/8/8/7K w - - 0 1"));
    check(passed.passed_pawns[0] == 1,
          "enemy pawn behind the passer does not prevent a passer");
    check(passed.passed_pawn_advance[0] == 3,
          "white e5 passer has advanced three ranks from its home rank");

    const auto advanced = extract_pawn_structure_features(
        fen("7k/8/8/4P3/8/8/8/7K w - - 0 1"));
    check(advanced.passed_pawns[0] == 1 &&
          advanced.passed_pawn_advance[0] == 3,
          "e5 passer advancement is measured consistently");
}

void support_and_empty_tests() {
    const auto unsupported = extract_pawn_structure_features(
        fen("7k/8/8/8/4P3/8/P7/7K w - - 0 1"));
    check(unsupported.supported_pawns[0] == 0,
          "no pawn is supported in the unsupported example");

    const auto supported = extract_pawn_structure_features(
        fen("7k/8/8/8/4P3/3P4/8/7K w - - 0 1"));
    check(supported.supported_pawns[0] == 1,
          "d3 pawn supports e4");

    const auto no_pawns = extract_pawn_structure_features(
        fen("7k/8/8/8/8/8/8/K7 w - - 0 1"));
    check(no_pawns == PawnStructureFeatures{},
          "position without pawns has zero pawn features");
}

void color_symmetry_tests() {
    const auto white = extract_pawn_structure_features(
        fen("7k/8/8/4P3/3P4/8/8/7K w - - 0 1"));
    const auto black = extract_pawn_structure_features(
        fen("7k/8/8/3p4/4p3/8/8/7K b - - 0 1"));

    check(white.isolated_pawns[0] == black.isolated_pawns[1],
          "isolated-pawn detection is color symmetric");
    check(white.doubled_pawns[0] == black.doubled_pawns[1],
          "doubled-pawn detection is color symmetric");
    check(white.passed_pawns[0] == black.passed_pawns[1],
          "passed-pawn detection is color symmetric");
    check(white.supported_pawns[0] == black.supported_pawns[1],
          "support detection is color symmetric");
    check(white.passed_pawn_advance[0] == black.passed_pawn_advance[1],
          "passed-pawn advancement is color symmetric");
}
} // namespace

int main() {
    isolation_and_doubling_tests();
    passed_pawn_tests();
    support_and_empty_tests();
    color_symmetry_tests();
    std::cout << "Pawn structure feature tests passed\n";
    return EXIT_SUCCESS;
}
