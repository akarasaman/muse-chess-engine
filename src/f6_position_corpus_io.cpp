#include "muse/f6_position_corpus_io.hpp"

#include <fstream>
#include <stdexcept>

namespace muse {
namespace {
void require_tsv_safe(const std::string& value, const char* field) {
    if (value.find_first_of("\t\r\n") != std::string::npos)
        throw std::runtime_error(std::string("F6 TSV field contains a delimiter: ") + field);
}
}

void write_f6_position_tsv(const F6PositionCorpus& corpus, const std::string& path) {
    std::ofstream out(path, std::ios::binary | std::ios::trunc);
    if (!out) throw std::runtime_error("Unable to open F6 position TSV: " + path);
    out << "id\tsplit\tcategory\tphase\tseed\tgame_index\tply\tside_to_move\tin_check\tmaterial\tfen\n";
    for (const auto& e : corpus.entries) {
        require_tsv_safe(e.id, "id");
        require_tsv_safe(e.split, "split");
        require_tsv_safe(e.category, "category");
        require_tsv_safe(e.phase, "phase");
        require_tsv_safe(e.side_to_move, "side_to_move");
        require_tsv_safe(e.material, "material");
        require_tsv_safe(e.fen, "fen");
        out << e.id << '\t' << e.split << '\t' << e.category << '\t' << e.phase << '\t'
            << e.seed << '\t' << e.game_index << '\t' << e.ply << '\t'
            << e.side_to_move << '\t' << (e.in_check ? "true" : "false") << '\t'
            << e.material << '\t' << e.fen << '\n';
    }
    out.flush();
    if (!out) throw std::runtime_error("Failed writing F6 position TSV: " + path);
}

void write_f6_game_inventory_tsv(const F6PositionCorpus& corpus, const std::string& path) {
    std::ofstream out(path, std::ios::binary | std::ios::trunc);
    if (!out) throw std::runtime_error("Unable to open F6 game inventory TSV: " + path);
    out << "split\tseed\tgame_index\n";
    for (const auto& game : corpus.primary_games)
        out << "primary\t" << game.seed << '\t' << game.game_index << '\n';
    for (const auto& game : corpus.heldout_games)
        out << "heldout\t" << game.seed << '\t' << game.game_index << '\n';
    out.flush();
    if (!out) throw std::runtime_error("Failed writing F6 game inventory TSV: " + path);
}

} // namespace muse
