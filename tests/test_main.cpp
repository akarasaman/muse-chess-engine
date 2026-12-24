#include "muse/position.hpp"

#include <bit>
#include <cstdlib>
#include <iostream>

namespace {
void require(bool condition, const char* message) {
    if (!condition) {
        std::cerr << "FAILED: " << message << '\n';
        std::exit(EXIT_FAILURE);
    }
}
}

int main() {
    const muse::Position position = muse::starting_position();

    require(std::popcount(position.occupancy()) == 32, "starting position has 32 occupied squares");
    require(std::popcount(position.occupancy(muse::Color::white)) == 16, "white has 16 pieces");
    require(std::popcount(position.occupancy(muse::Color::black)) == 16, "black has 16 pieces");
    require(position.side_to_move == muse::Color::white, "white moves first");
    require(position.castling == muse::CastlingRights{true, true, true, true}, "all castling rights initially available");
    require(position.en_passant_square == muse::no_square, "no initial en-passant square");

    std::cout << "All foundation smoke tests passed.\n";
    return EXIT_SUCCESS;
}
