#pragma once

#include "muse/position_corpus.hpp"

#include <cstdint>
#include <string>
#include <vector>

namespace muse {

struct F6GameId {
    std::uint64_t seed{0};
    std::size_t game_index{0};

    friend bool operator==(const F6GameId&, const F6GameId&) = default;
};

struct F6PositionCorpus {
    std::vector<PositionCorpusEntry> entries;
    std::vector<F6GameId> primary_games;
    std::vector<F6GameId> heldout_games;
    std::uint64_t master_seed{20261230};
};

[[nodiscard]] F6PositionCorpus generate_f6_position_corpus(
    std::uint64_t master_seed = 20261230,
    std::size_t game_count = 512,
    std::size_t max_plies = 180);

[[nodiscard]] bool validate_f6_position_corpus(
    const F6PositionCorpus& corpus,
    const std::vector<PositionCorpusEntry>& frozen_f5_entries = {},
    std::string* error = nullptr);

} // namespace muse
