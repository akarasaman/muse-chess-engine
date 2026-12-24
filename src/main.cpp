#include "muse/position.hpp"

#include <iostream>
#include <bit>

int main() {
    const muse::Position position = muse::starting_position();
    std::cout << "MUSE CHESS ENGINE foundation scaffold\n";
    std::cout << "Occupied squares: " << std::popcount(position.occupancy()) << '\n';
    std::cout << "Move generation: not implemented in Phase 0 scaffold yet\n";
    return 0;
}
