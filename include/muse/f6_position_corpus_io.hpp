#pragma once

#include "muse/f6_position_corpus.hpp"

#include <string>

namespace muse {

void write_f6_position_tsv(const F6PositionCorpus& corpus, const std::string& path);
void write_f6_game_inventory_tsv(const F6PositionCorpus& corpus, const std::string& path);

} // namespace muse
