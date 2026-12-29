#include "muse/position_corpus.hpp"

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

struct Candidate {
    PositionCorpusEntry entry;
    std::uint64_t order_key{0};
};

std::uint64_t mix64(std::uint64_t value) {
    value += 0x9e3779b97f4a7c15ULL;
    value = (value ^ (value >> 30)) * 0xbf58476d1ce4e5b9ULL;
    value = (value ^ (value >> 27)) * 0x94d049bb133111ebULL;
    return value ^ (value >> 31);
}

std::string position_identity(const Position& position) {
    const std::string fen = to_fen(position);
    std::istringstream input(fen);
    std::string board, side, castling, ep;
    input >> board >> side >> castling >> ep;
    return board + " " + side + " " + castling + " " + ep;
}

std::string material_summary(const Position& position) {
    constexpr std::array<char, 5> names{'P', 'N', 'B', 'R', 'Q'};
    std::ostringstream out;
    for (const Color color : {Color::white, Color::black}) {
        out << (color == Color::white ? 'w' : 'b');
        for (std::size_t type = 0; type < names.size(); ++type) {
            out << names[type]
                << std::popcount(position.pieces_of(color, static_cast<PieceType>(type)));
        }
        if (color == Color::white) out << '_';
    }
    return out.str();
}

std::string phase_of(const Position& position) {
    unsigned non_king_pieces = 0;
    for (const Color color : {Color::white, Color::black}) {
        for (std::size_t type = 0; type < 5; ++type) {
            non_king_pieces += std::popcount(
                position.pieces_of(color, static_cast<PieceType>(type)));
        }
    }
    if (non_king_pieces >= 22) return "opening";
    if (non_king_pieces >= 10) return "middlegame";
    return "endgame";
}

std::string category_of(Position& position) {
    if (in_check(position, position.side_to_move)) return "in_check";
    const auto legal = generate_legal_moves(position);
    std::size_t legal_captures = 0;
    for (const Move& move : legal) {
        if (piece_at(position, move.to) != Piece::none || move.is_en_passant)
            ++legal_captures;
    }
    return legal_captures >= 2 ? "capture_rich" : "quiet";
}

} // namespace

std::vector<PositionCorpusEntry> generate_f4_position_corpus(
    std::uint64_t master_seed, std::size_t game_count, std::size_t max_plies) {
    if (game_count < 32 || game_count > 512 || max_plies < 80 || max_plies > 400) {
        throw std::invalid_argument("F4 generator requires 32-512 games and 80-400 plies");
    }

    std::array<std::array<std::vector<Candidate>, 3>, 3> buckets;
    const auto category_index = [](const std::string& category) -> std::size_t {
        if (category == "in_check") return 0;
        if (category == "capture_rich") return 1;
        return 2;
    };
    const auto phase_index = [](const std::string& phase) -> std::size_t {
        if (phase == "opening") return 0;
        if (phase == "middlegame") return 1;
        return 2;
    };

    std::unordered_set<std::string> seen;
    std::size_t unique_counter = 0;
    for (std::size_t game = 0; game < game_count; ++game) {
        const std::uint64_t game_seed = mix64(master_seed ^
            (static_cast<std::uint64_t>(game) * 0x9e3779b97f4a7c15ULL));
        std::mt19937_64 random(game_seed);
        Position position = starting_position();
        GameHistory history(position);

        for (std::size_t ply = 1; ply <= max_plies; ++ply) {
            if (adjudicate_game(position, history).terminal()) break;
            auto legal = generate_legal_moves(position);
            if (legal.empty()) break;
            const Move move = legal[static_cast<std::size_t>(random() % legal.size())];
            UndoState undo;
            if (!make_move(position, move, undo)) {
                throw std::runtime_error("Legal playout generated a move that could not be applied");
            }
            history.record(position);
            if (adjudicate_game(position, history).terminal()) break;

            if (ply < 8) continue;
            const std::string identity = position_identity(position);
            if (!seen.insert(identity).second) continue;

            PositionCorpusEntry entry;
            entry.id = "f4_candidate_" + std::to_string(unique_counter++);
            entry.category = category_of(position);
            entry.phase = phase_of(position);
            entry.seed = game_seed;
            entry.game_index = game;
            entry.ply = ply;
            entry.side_to_move =
                position.side_to_move == Color::white ? "white" : "black";
            entry.in_check = in_check(position, position.side_to_move);
            entry.material = material_summary(position);
            entry.fen = to_fen(position);

            const std::uint64_t order_key = mix64(
                game_seed ^ (static_cast<std::uint64_t>(ply) << 32) ^
                static_cast<std::uint64_t>(category_index(entry.category) * 17 +
                                           phase_index(entry.phase)));
            buckets[category_index(entry.category)][phase_index(entry.phase)]
                .push_back({std::move(entry), order_key});
        }
    }

    // Pre-registered quotas: 16/8 check, 48/24 capture-aftermath, and
    // 64/32 quiet positions for primary/held-out splits respectively.
    constexpr std::array<std::size_t, 3> primary_quota{16, 48, 64};
    constexpr std::array<std::size_t, 3> heldout_quota{8, 24, 32};
    constexpr std::array<const char*, 3> category_names{
        "in_check", "capture_rich", "quiet"};
    std::vector<PositionCorpusEntry> result;
    result.reserve(192);

    for (std::size_t category = 0; category < 3; ++category) {
        for (auto& phase_bucket : buckets[category]) {
            std::sort(phase_bucket.begin(), phase_bucket.end(),
                [](const Candidate& lhs, const Candidate& rhs) {
                    if (lhs.order_key != rhs.order_key) return lhs.order_key < rhs.order_key;
                    return lhs.entry.id < rhs.entry.id;
                });
        }

        std::array<std::size_t, 3> offsets{};
        const std::size_t wanted = primary_quota[category] + heldout_quota[category];
        std::vector<Candidate> selected;
        selected.reserve(wanted);
        while (selected.size() < wanted) {
            bool progressed = false;
            for (std::size_t phase = 0; phase < 3 && selected.size() < wanted; ++phase) {
                auto& bucket = buckets[category][phase];
                if (offsets[phase] < bucket.size()) {
                    selected.push_back(bucket[offsets[phase]++]);
                    progressed = true;
                }
            }
            if (!progressed) {
                throw std::runtime_error(std::string("Insufficient F4 candidates for category ") +
                                         category_names[category] + "; generated " +
                                         std::to_string(selected.size()) + " of " +
                                         std::to_string(wanted));
            }
        }

        for (std::size_t i = 0; i < selected.size(); ++i) {
            auto entry = std::move(selected[i].entry);
            entry.split = i < primary_quota[category] ? "primary" : "heldout";
            entry.id = "f4_" + std::string(category_names[category]) + "_" +
                       std::to_string(i + 1);
            result.push_back(std::move(entry));
        }
    }

    std::sort(result.begin(), result.end(),
        [](const PositionCorpusEntry& lhs, const PositionCorpusEntry& rhs) {
            if (lhs.split != rhs.split) return lhs.split < rhs.split;
            if (lhs.category != rhs.category) return lhs.category < rhs.category;
            return lhs.id < rhs.id;
        });

    std::string error;
    if (!validate_f4_position_corpus(result, &error)) {
        throw std::runtime_error("Generated F4 corpus failed validation: " + error);
    }
    return result;
}

bool validate_f4_position_corpus(
    const std::vector<PositionCorpusEntry>& entries, std::string* error) {
    const auto fail = [&](const std::string& message) {
        if (error) *error = message;
        return false;
    };
    if (entries.size() != 192) return fail("expected exactly 192 entries");
    std::unordered_set<std::string> ids;
    std::unordered_set<std::string> positions;
    std::array<std::size_t, 3> primary{};
    std::array<std::size_t, 3> heldout{};
    std::array<std::size_t, 3> phases{};
    std::array<std::size_t, 2> sides{};
    std::array<std::array<std::size_t, 2>, 2> split_sides{};
    for (const auto& entry : entries) {
        if (!ids.insert(entry.id).second) return fail("duplicate entry ID");
        Position position{};
        if (!parse_fen(entry.fen, position) || !is_position_legal(position))
            return fail("invalid FEN or structurally illegal position: " + entry.id);
        if (generate_legal_moves(position).empty())
            return fail("terminal root: " + entry.id);
        if (!positions.insert(position_identity(position)).second)
            return fail("duplicate position identity: " + entry.id);
        const std::size_t category = entry.category == "in_check" ? 0 :
            entry.category == "capture_rich" ? 1 :
            entry.category == "quiet" ? 2 : 3;
        if (category >= 3) return fail("unknown category: " + entry.category);
        const std::size_t phase = entry.phase == "opening" ? 0 :
            entry.phase == "middlegame" ? 1 :
            entry.phase == "endgame" ? 2 : 3;
        if (phase >= 3) return fail("unknown phase: " + entry.phase);
        const std::size_t side = entry.side_to_move == "white" ? 0 :
            entry.side_to_move == "black" ? 1 : 2;
        if (side >= 2) return fail("unknown side to move");
        if (entry.in_check != in_check(position, position.side_to_move))
            return fail("check-status metadata mismatch: " + entry.id);
        if ((entry.category == "in_check") != entry.in_check)
            return fail("category/check metadata mismatch: " + entry.id);
        std::size_t captures = 0;
        for (const Move& move : generate_legal_moves(position)) {
            if (piece_at(position, move.to) != Piece::none || move.is_en_passant)
                ++captures;
        }
        if (entry.category == "capture_rich" && captures < 2)
            return fail("capture-rich category has fewer than two legal captures: " + entry.id);
        if (entry.category == "quiet" && captures >= 2)
            return fail("quiet category has two or more legal captures: " + entry.id);
        if (entry.side_to_move !=
            (position.side_to_move == Color::white ? "white" : "black"))
            return fail("side metadata mismatch: " + entry.id);
        const std::size_t split = entry.split == "primary" ? 0 :
            entry.split == "heldout" ? 1 : 2;
        if (split == 2) return fail("unknown split: " + entry.split);
        if (split == 0) ++primary[category];
        else ++heldout[category];
        ++split_sides[split][side];
        ++phases[phase];
        ++sides[side];
    }
    if (primary != std::array<std::size_t, 3>{16, 48, 64})
        return fail("primary category quotas do not match pre-registration");
    if (heldout != std::array<std::size_t, 3>{8, 24, 32})
        return fail("held-out category quotas do not match pre-registration");
    if (std::any_of(phases.begin(), phases.end(), [](std::size_t count) { return count == 0; }))
        return fail("one or more game phases are absent");
    if (std::any_of(sides.begin(), sides.end(), [](std::size_t count) { return count == 0; }))
        return fail("one or more sides to move are absent");
    for (const auto& split : split_sides) {
        if (std::any_of(split.begin(), split.end(),
                        [](std::size_t count) { return count == 0; }))
            return fail("one or more splits omit a side to move");
    }
    return true;
}

} // namespace muse
