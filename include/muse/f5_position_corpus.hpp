#pragma once
#include "muse/position.hpp"
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>
namespace muse {
struct F5PositionCorpusEntry {
    std::string id, split, category, phase;
    std::uint64_t seed{0};
    std::size_t game_index{0}, ply{0};
    std::string side_to_move;
    bool in_check{false};
    std::string material, fen;
};
[[nodiscard]] std::vector<F5PositionCorpusEntry> generate_f5_position_corpus(
    std::uint64_t master_seed = 20261229, std::size_t game_count = 128,
    std::size_t max_plies = 220);
[[nodiscard]] bool validate_f5_position_corpus(
    const std::vector<F5PositionCorpusEntry>& entries, std::string* error = nullptr);
} // namespace muse
