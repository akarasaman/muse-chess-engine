#include "muse/position_corpus.hpp"

#include "muse/game.hpp"
#include "muse/rules.hpp"

#include <array>
#include <cstdlib>
#include <iostream>
#include <string>

namespace {
void check(bool condition, const char* message) {
    if (!condition) {
        std::cerr << "FAIL: " << message << '\n';
        std::exit(EXIT_FAILURE);
    }
}
}

int main() {
    const auto first = muse::generate_f4_position_corpus();
    const auto second = muse::generate_f4_position_corpus();
    std::string error;
    check(muse::validate_f4_position_corpus(first, &error),
          "generated F4 corpus passes structural validation");
    check(first.size() == 192, "F4 corpus contains 192 positions");
    check(first.size() == second.size(), "repeated generation has same size");

    std::array<std::size_t, 3> primary{};
    std::array<std::size_t, 3> heldout{};
    const auto category_index = [](const std::string& category) {
        return category == "in_check" ? 0U :
               category == "capture_rich" ? 1U : 2U;
    };
    for (std::size_t i = 0; i < first.size(); ++i) {
        const auto& a = first[i];
        const auto& b = second[i];
        check(a.id == b.id && a.fen == b.fen && a.seed == b.seed &&
                  a.game_index == b.game_index && a.ply == b.ply &&
                  a.category == b.category && a.phase == b.phase &&
                  a.split == b.split,
              "fixed master seed reproduces exact ordered corpus");
        if (a.split == "primary") ++primary[category_index(a.category)];
        else ++heldout[category_index(a.category)];
        muse::Position position{};
        check(muse::parse_fen(a.fen, position), "every generated FEN parses");
        check(muse::is_position_legal(position), "every generated root is structurally legal");
        check(!muse::generate_legal_moves(position).empty(),
              "every generated root has a legal continuation");
        check(a.in_check == muse::in_check(position, position.side_to_move),
              "check status metadata matches position");
    }
    check(primary == std::array<std::size_t, 3>{16, 48, 64},
          "primary split has preregistered category quotas");
    check(heldout == std::array<std::size_t, 3>{8, 24, 32},
          "heldout split has preregistered category quotas");
    std::cout << "F4 deterministic legal-position corpus tests passed\n";
    return EXIT_SUCCESS;
}
