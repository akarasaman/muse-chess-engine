#include "muse/f6_position_corpus.hpp"
#include "muse/f6_position_corpus_io.hpp"

#include <algorithm>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <iostream>
#include <string>

namespace {
void check(bool ok, const char* message) {
    if (!ok) { std::cerr << "FAIL: " << message << '\n'; std::exit(EXIT_FAILURE); }
}
}

int main() {
    const auto a = muse::generate_f6_position_corpus();
    const auto b = muse::generate_f6_position_corpus();
    std::string error;
    check(muse::validate_f6_position_corpus(a, {}, &error), error.c_str());
    check(a.entries.size() == 384, "F6 contains 384 roots");
    check(a.primary_games.size() == 256 && a.heldout_games.size() == 256,
          "F6 source games split 256/256");
    for (std::size_t i = 0; i < a.entries.size(); ++i) {
        check(a.entries[i].id == b.entries[i].id &&
              a.entries[i].fen == b.entries[i].fen &&
              a.entries[i].seed == b.entries[i].seed &&
              a.entries[i].game_index == b.entries[i].game_index &&
              a.entries[i].split == b.entries[i].split,
              "F6 generation is deterministic");
    }

    auto collision = a;
    collision.heldout_games[0] = collision.primary_games[0];
    check(!muse::validate_f6_position_corpus(collision, {}, &error),
          "injected source-game overlap is rejected");

    auto provenance_collision = a;
    auto it = provenance_collision.entries.begin();
    while (it != provenance_collision.entries.end() && it->split != "heldout") ++it;
    check(it != provenance_collision.entries.end(), "held-out entry exists");
    it->seed = provenance_collision.primary_games[0].seed;
    it->game_index = provenance_collision.primary_games[0].game_index;
    check(!muse::validate_f6_position_corpus(provenance_collision, {}, &error),
          "position provenance from other partition is rejected");

    auto synthetic_f5 = a.entries.front();
    check(!muse::validate_f6_position_corpus(a, {synthetic_f5}, &error),
          "an exact position identity shared with F5 is rejected");

    const auto temp = std::filesystem::temp_directory_path();
    const auto positions_a = temp / "muse_f6_positions_a.tsv";
    const auto positions_b = temp / "muse_f6_positions_b.tsv";
    const auto games_a = temp / "muse_f6_games_a.tsv";
    muse::write_f6_position_tsv(a, positions_a.string());
    muse::write_f6_position_tsv(b, positions_b.string());
    muse::write_f6_game_inventory_tsv(a, games_a.string());
    const auto read_all = [](const std::filesystem::path& path) {
        std::ifstream input(path, std::ios::binary);
        return std::string(std::istreambuf_iterator<char>(input), std::istreambuf_iterator<char>());
    };
    const auto serialized = read_all(positions_a);
    const auto games_serialized = read_all(games_a);
    check(serialized == read_all(positions_b), "F6 TSV export is byte deterministic");
    check(std::count(serialized.begin(), serialized.end(), '\\n') == 385,
          "F6 position TSV has header plus 384 rows");
    check(std::count(games_serialized.begin(), games_serialized.end(), '\\n') == 513,
          "F6 game TSV has header plus 512 rows");
    std::filesystem::remove(positions_a);
    std::filesystem::remove(positions_b);
    std::filesystem::remove(games_a);

    std::cout << "F6 game-disjoint corpus tests passed\n";
    return EXIT_SUCCESS;
}
