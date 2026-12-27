#include "muse/f5_position_corpus.hpp"
#include "muse/rules.hpp"
#include <array>
#include <cstdlib>
#include <iostream>
#include <string>
int main() {
    const auto a = muse::generate_f5_position_corpus();
    const auto b = muse::generate_f5_position_corpus();
    std::string error;
    if (!muse::validate_f5_position_corpus(a, &error)) {
        std::cerr << "F5 validation failed: " << error << '\n'; return EXIT_FAILURE;
    }
    if (a.size() != 384 || b.size() != a.size()) return EXIT_FAILURE;
    for (std::size_t i=0;i<a.size();++i) {
        if (a[i].id != b[i].id || a[i].fen != b[i].fen || a[i].seed != b[i].seed ||
            a[i].split != b[i].split || a[i].category != b[i].category ||
            a[i].side_to_move != b[i].side_to_move) {
            std::cerr << "F5 deterministic generation mismatch\n"; return EXIT_FAILURE;
        }
        muse::Position p{};
        if (!muse::parse_fen(a[i].fen,p) || !muse::is_position_legal(p) ||
            muse::generate_legal_moves(p).empty()) return EXIT_FAILURE;
    }
    std::array<std::size_t,3> primary{}, heldout{};
    for (const auto& e:a) {
        auto idx=e.category=="in_check"?0U:e.category=="capture_rich"?1U:2U;
        (e.split=="primary"?primary:heldout)[idx]++;
    }
    if (primary != std::array<std::size_t,3>{32,96,128} ||
        heldout != std::array<std::size_t,3>{16,48,64}) return EXIT_FAILURE;
    std::cout << "F5 deterministic 384-position corpus tests passed\n";
    return EXIT_SUCCESS;
}