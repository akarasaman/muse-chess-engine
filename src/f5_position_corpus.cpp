#include "muse/f5_position_corpus.hpp"

#include "muse/game.hpp"
#include "muse/rules.hpp"

#include <algorithm>
#include <array>
#include <bit>
#include <random>
#include <sstream>
#include <stdexcept>
#include <unordered_set>

namespace muse {
namespace {
struct Candidate { PositionCorpusEntry entry; std::uint64_t key{0}; };

std::uint64_t mix_f5(std::uint64_t x) {
    x += 0x9e3779b97f4a7c15ULL;
    x = (x ^ (x >> 30)) * 0xbf58476d1ce4e5b9ULL;
    x = (x ^ (x >> 27)) * 0x94d049bb133111ebULL;
    return x ^ (x >> 31);
}
std::string identity_f5(const Position& p) {
    std::istringstream in(to_fen(p));
    std::string board, side, castling, ep;
    in >> board >> side >> castling >> ep;
    return board + " " + side + " " + castling + " " + ep;
}
std::string phase_f5(const Position& p) {
    unsigned count = 0;
    for (const Color c : {Color::white, Color::black})
        for (std::size_t t = 0; t < 5; ++t)
            count += std::popcount(p.pieces_of(c, static_cast<PieceType>(t)));
    return count >= 22 ? "opening" : count >= 10 ? "middlegame" : "endgame";
}
std::string category_f5(Position& p) {
    if (in_check(p, p.side_to_move)) return "in_check";
    std::size_t captures = 0;
    for (const Move& m : generate_legal_moves(p))
        if (piece_at(p, m.to) != Piece::none || m.is_en_passant) ++captures;
    return captures >= 2 ? "capture_rich" : "quiet";
}
std::string material_f5(const Position& p) {
    constexpr std::array<char, 5> names{'P','N','B','R','Q'};
    std::ostringstream out;
    for (const Color c : {Color::white, Color::black}) {
        out << (c == Color::white ? 'w' : 'b');
        for (std::size_t t = 0; t < names.size(); ++t)
            out << names[t] << std::popcount(p.pieces_of(c, static_cast<PieceType>(t)));
        if (c == Color::white) out << '_';
    }
    return out.str();
}
std::size_t cat_index(const std::string& s) {
    return s == "in_check" ? 0 : s == "capture_rich" ? 1 : 2;
}
std::size_t phase_index_f5(const std::string& s) {
    return s == "opening" ? 0 : s == "middlegame" ? 1 : 2;
}
} // namespace

std::vector<PositionCorpusEntry> generate_f5_position_corpus(
    std::uint64_t master_seed, std::size_t game_count, std::size_t max_plies) {
    if (master_seed == 20261228)
        throw std::invalid_argument("F5 master seed must differ from frozen F4 seed");
    if (game_count < 128 || game_count > 2048 || max_plies < 80 || max_plies > 400)
        throw std::invalid_argument("F5 generator requires 128-2048 games and 80-400 plies");

    std::array<std::array<std::array<std::vector<Candidate>, 3>, 2>, 3> buckets;
    std::unordered_set<std::string> seen;
    std::size_t serial = 0;
    for (std::size_t game = 0; game < game_count; ++game) {
        const auto game_seed = mix_f5(master_seed ^
            (static_cast<std::uint64_t>(game) * 0xd6e8feb86659fd93ULL));
        std::mt19937_64 rng(game_seed);
        Position p = starting_position();
        GameHistory history(p);
        for (std::size_t ply = 1; ply <= max_plies; ++ply) {
            if (adjudicate_game(p, history).terminal()) break;
            const auto legal = generate_legal_moves(p);
            if (legal.empty()) break;
            const Move move = legal[static_cast<std::size_t>(rng() % legal.size())];
            UndoState undo;
            if (!make_move(p, move, undo))
                throw std::runtime_error("F5 legal playout move could not be applied");
            history.record(p);
            if (adjudicate_game(p, history).terminal() || ply < 8) continue;
            const auto identity = identity_f5(p);
            if (!seen.insert(identity).second) continue;

            PositionCorpusEntry e;
            e.id = "f5_candidate_" + std::to_string(serial++);
            e.category = category_f5(p);
            e.phase = phase_f5(p);
            e.seed = game_seed;
            e.game_index = game;
            e.ply = ply;
            e.side_to_move = p.side_to_move == Color::white ? "white" : "black";
            e.in_check = in_check(p, p.side_to_move);
            e.material = material_f5(p);
            e.fen = to_fen(p);
            const auto side = p.side_to_move == Color::white ? 0U : 1U;
            const auto key = mix_f5(game_seed ^ (static_cast<std::uint64_t>(ply) << 32) ^
                (static_cast<std::uint64_t>(cat_index(e.category)) << 8) ^
                static_cast<std::uint64_t>(phase_index_f5(e.phase)));
            buckets[cat_index(e.category)][side][phase_index_f5(e.phase)]
                .push_back({std::move(e), key});
        }
    }

    constexpr std::array<std::size_t, 3> primary{32, 96, 128};
    constexpr std::array<std::size_t, 3> heldout{16, 48, 64};
    constexpr std::array<const char*, 3> names{"in_check", "capture_rich", "quiet"};
    std::vector<PositionCorpusEntry> result;
    result.reserve(384);
    for (std::size_t cat = 0; cat < 3; ++cat) {
        for (std::size_t side = 0; side < 2; ++side) {
            for (auto& phase : buckets[cat][side])
                std::sort(phase.begin(), phase.end(), [](const Candidate& a, const Candidate& b) {
                    return a.key != b.key ? a.key < b.key : a.entry.id < b.entry.id;
                });
            const std::size_t side_total = (primary[cat] + heldout[cat]) / 2;
            std::array<std::size_t, 3> offsets{};
            std::vector<Candidate> selected;
            selected.reserve(side_total);
            while (selected.size() < side_total) {
                bool progressed = false;
                for (std::size_t phase = 0; phase < 3 && selected.size() < side_total; ++phase) {
                    auto& bucket = buckets[cat][side][phase];
                    if (offsets[phase] < bucket.size()) {
                        selected.push_back(bucket[offsets[phase]++]);
                        progressed = true;
                    }
                }
                if (!progressed)
                    throw std::runtime_error(std::string("Insufficient F5 candidates for ") +
                        names[cat] + (side == 0 ? " white-to-move" : " black-to-move") +
                        ": generated " + std::to_string(selected.size()) + " of " +
                        std::to_string(side_total) + "; increase game_count");
            }
            const std::size_t primary_side = primary[cat] / 2;
            for (std::size_t i = 0; i < selected.size(); ++i) {
                auto e = std::move(selected[i].entry);
                e.split = i < primary_side ? "primary" : "heldout";
                e.id = std::string("f5_") + names[cat] + "_" +
                    (side == 0 ? "white_" : "black_") + std::to_string(i + 1);
                result.push_back(std::move(e));
            }
        }
    }
    std::sort(result.begin(), result.end(), [](const auto& a, const auto& b) {
        if (a.split != b.split) return a.split < b.split;
        if (a.category != b.category) return a.category < b.category;
        if (a.side_to_move != b.side_to_move) return a.side_to_move < b.side_to_move;
        return a.id < b.id;
    });
    std::string error;
    if (!validate_f5_position_corpus(result, {}, &error))
        throw std::runtime_error("Generated F5 corpus failed validation: " + error);
    return result;
}

bool validate_f5_position_corpus(const std::vector<PositionCorpusEntry>& entries,
    const std::vector<PositionCorpusEntry>& f4_entries, std::string* error) {
    const auto fail = [&](const std::string& s) { if (error) *error = s; return false; };
    if (entries.size() != 384) return fail("expected exactly 384 F5 entries");
    std::unordered_set<std::string> ids, positions, f4_positions;
    for (const auto& e : f4_entries) {
        Position p{};
        if (!parse_fen(e.fen, p)) return fail("invalid F4 FEN during overlap check");
        f4_positions.insert(identity_f5(p));
    }
    // split x category x side; exact balanced quotas are frozen.
    std::array<std::array<std::array<std::size_t,2>,3>,2> expected{};
    expected[0][0] = {16,16}; expected[0][1] = {48,48}; expected[0][2] = {64,64};
    expected[1][0] = {8,8}; expected[1][1] = {24,24}; expected[1][2] = {32,32};
    std::array<std::array<std::array<std::size_t,2>,3>,2> counts{};
    for (const auto& e : entries) {
        if (!ids.insert(e.id).second) return fail("duplicate F5 ID");
        Position p{};
        if (!parse_fen(e.fen, p) || !is_position_legal(p) ||
            generate_legal_moves(p).empty()) return fail("invalid or terminal F5 root: " + e.id);
        const auto identity = identity_f5(p);
        if (!positions.insert(identity).second) return fail("duplicate F5 position: " + e.id);
        if (f4_positions.contains(identity)) return fail("F5/F4 root overlap: " + e.id);
        const auto cat = e.category == "in_check" ? 0U :
            e.category == "capture_rich" ? 1U : e.category == "quiet" ? 2U : 3U;
        const auto side = e.side_to_move == "white" ? 0U : e.side_to_move == "black" ? 1U : 2U;
        const auto split = e.split == "primary" ? 0U : e.split == "heldout" ? 1U : 2U;
        if (cat >= 3 || side >= 2 || split >= 2) return fail("unknown F5 metadata: " + e.id);
        if (e.in_check != in_check(p, p.side_to_move) ||
            e.in_check != (e.category == "in_check") ||
            e.side_to_move != (p.side_to_move == Color::white ? "white" : "black"))
            return fail("F5 metadata mismatch: " + e.id);
        std::size_t captures = 0;
        for (const Move& m : generate_legal_moves(p))
            if (piece_at(p, m.to) != Piece::none || m.is_en_passant) ++captures;
        if (e.category == "capture_rich" && captures < 2)
            return fail("F5 capture-rich category mismatch: " + e.id);
        if (e.category == "quiet" && captures >= 2)
            return fail("F5 quiet category mismatch: " + e.id);
        ++counts[split][cat][side];
    }
    if (counts != expected) return fail("F5 split/category/side quotas are not exactly balanced");
    return true;
}
} // namespace muse
