#pragma once

#include "muse/position.hpp"

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace muse {

struct PositionCorpusEntry {
    std::string id;
    std::string split;
    std::string category;
    std::string phase;
    std::uint64_t seed{0};
    std::size_t game_index{0};
    std::size_t ply{0};
    std::string side_to_move;
    bool in_check{false};
    std::string material;
    std::string fen;
};

// Deterministic legal playout corpus. The master seed, game count, ply limit,
// category quotas, and split sizes are part of the F4 pre-registration.
[[nodiscard]] std::vector<PositionCorpusEntry> generate_f4_position_corpus(
    std::uint64_t master_seed = 20261228,
    std::size_t game_count = 64,
    std::size_t max_plies = 180);

[[nodiscard]] bool validate_f4_position_corpus(
    const std::vector<PositionCorpusEntry>& entries,
    std::string* error = nullptr);

} // namespace muse
