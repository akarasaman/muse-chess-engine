#include "muse/f5_position_corpus.hpp"

#include "muse/position_corpus.hpp"

#include <cstdlib>
#include <iostream>
#include <string>

namespace {
void check(bool ok, const char* message) {
    if (!ok) { std::cerr << "FAIL: " << message << '\n'; std::exit(EXIT_FAILURE); }
}
}
int main() {
    const auto f4 = muse::generate_f4_position_corpus();
    const auto a = muse::generate_f5_position_corpus();
    const auto b = muse::generate_f5_position_corpus();
    std::string error;
    check(muse::validate_f5_position_corpus(a, f4, &error), error.c_str());
    check(a.size() == 384 && b.size() == a.size(), "F5 contains 384 deterministic roots");
    for (std::size_t i = 0; i < a.size(); ++i) {
        check(a[i].id == b[i].id && a[i].fen == b[i].fen &&
              a[i].seed == b[i].seed && a[i].split == b[i].split &&
              a[i].category == b[i].category && a[i].side_to_move == b[i].side_to_move,
              "F5 fixed seed reproduces exact ordered corpus");
    }
    std::cout << "F5 independent balanced corpus tests passed\n";
    return EXIT_SUCCESS;
}
