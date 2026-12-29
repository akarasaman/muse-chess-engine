#pragma once

#include "muse/position_corpus.hpp"

#include <cstdint>
#include <string>
#include <vector>

namespace muse {

// Independent F5 corpus. The seed and quotas are frozen by Phase 2F-H.
[[nodiscard]] std::vector<PositionCorpusEntry> generate_f5_position_corpus(
    std::uint64_t master_seed = 20261229,
    std::size_t game_count = 256,
    std::size_t max_plies = 180);

[[nodiscard]] bool validate_f5_position_corpus(
    const std::vector<PositionCorpusEntry>& entries,
    const std::vector<PositionCorpusEntry>& f4_entries,
    std::string* error = nullptr);

} // namespace muse
