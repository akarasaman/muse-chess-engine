#include "muse/f6_position_corpus.hpp"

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
    std::uint64_t rank{0};
};

std::uint64_t mix_f6(std::uint64_t x) {
    x += 0x9e3779b97f4a7c15ULL;
    x = (x ^ (x >> 30)) * 0xbf58476d1ce4e5b9ULL;
    x = (x ^ (x >> 27)) * 0x94d049bb133111ebULL;
    return x ^ (x >> 31);
}

std::string identity_f6(const Position& p) {
    std::istringstream in(to_fen(p));
    std::string board, side, castling, ep;
    in >> board >> side >> castling >> ep;
    return board + " " + side + " " + castling + " " + ep;
}

std::string phase_f6(const Position& p) {
    unsigned count = 0;
    for (const Color c : {Color::white, Color::black})
        for (std::size_t t = 0; t < 5; ++t)
            count += std::popcount(p.pieces_of(c, static_cast<PieceType>(t)));
    return count >= 22 ? "opening" : count >= 10 ? "middlegame" : "endgame";
}

std::string material_f6(const Position& p) {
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

std::size_t category_index(const std::string& s) {
    return s == "in_check" ? 0U : s == "capture_rich" ? 1U : 2U;
}

std::size_t side_index(const std::string& s) {
    return s == "white" ? 0U : 1U;
}

std::string category_of(Position& p) {
    if (in_check(p, p.side_to_move)) return "in_check";
    std::size_t captures = 0;
    for (const Move& m : generate_legal_moves(p))
        if (piece_at(p, m.to) != Piece::none || m.is_en_passant) ++captures;
    return captures >= 2 ? "capture_rich" : "quiet";
}

} // namespace

F6PositionCorpus generate_f6_position_corpus(
    std::uint64_t master_seed, std::size_t game_count, std::size_t max_plies) {
    if (game_count != 512 || max_plies < 80 || max_plies > 400)
        throw std::invalid_argument("F6 requires exactly 512 games and 80-400 plies");

    F6PositionCorpus corpus;
    corpus.master_seed = master_seed;
    std::vector<F6GameId> inventory;
    inventory.reserve(game_count);
    for (std::size_t game = 0; game < game_count; ++game)
        inventory.push_back({mix_f6(master_seed ^
            (static_cast<std::uint64_t>(game) * 0xd6e8feb86659fd93ULL)), game});

    // Partition source games first. No positions are generated until this split is fixed.
    std::sort(inventory.begin(), inventory.end(), [&](const F6GameId& a, const F6GameId& b) {
        const auto ka = mix_f6(master_seed ^ a.seed ^
            (static_cast<std::uint64_t>(a.game_index) * 0x9e3779b97f4a7c15ULL));
        const auto kb = mix_f6(master_seed ^ b.seed ^
            (static_cast<std::uint64_t>(b.game_index) * 0x9e3779b97f4a7c15ULL));
        return ka != kb ? ka < kb : a.game_index < b.game_index;
    });
    corpus.primary_games.assign(inventory.begin(), inventory.begin() + 256);
    corpus.heldout_games.assign(inventory.begin() + 256, inventory.end());

    using PhaseBuckets = std::array<std::vector<Candidate>, 3>;
    std::array<std::array<std::array<PhaseBuckets, 2>, 3>, 2> buckets;
    std::unordered_set<std::string> seen;
    std::size_t serial = 0;

    for (std::size_t split = 0; split < 2; ++split) {
        const auto& games = split == 0 ? corpus.primary_games : corpus.heldout_games;
        for (const auto& game_id : games) {
            std::mt19937_64 rng(game_id.seed);
            Position p = starting_position();
            GameHistory history(p);
            for (std::size_t ply = 1; ply <= max_plies; ++ply) {
                if (adjudicate_game(p, history).terminal()) break;
                const auto legal = generate_legal_moves(p);
                if (legal.empty()) break;
                const Move move = legal[static_cast<std::size_t>(rng() % legal.size())];
                UndoState undo;
                if (!make_move(p, move, undo))
                    throw std::runtime_error("F6 legal playout move could not be applied");
                history.record(p);
                if (ply < 8 || adjudicate_game(p, history).terminal()) continue;
                const auto identity = identity_f6(p);
                if (!seen.insert(identity).second) continue;

                PositionCorpusEntry e;
                e.id = "f6_candidate_" + std::to_string(serial++);
                e.split = split == 0 ? "primary" : "heldout";
                e.category = category_of(p);
                e.phase = phase_f6(p);
                e.seed = game_id.seed;
                e.game_index = game_id.game_index;
                e.ply = ply;
                e.side_to_move = p.side_to_move == Color::white ? "white" : "black";
                e.in_check = in_check(p, p.side_to_move);
                e.material = material_f6(p);
                e.fen = to_fen(p);
                const auto cat = category_index(e.category);
                const auto side = side_index(e.side_to_move);
                const auto phase = e.phase == "opening" ? 0U : e.phase == "middlegame" ? 1U : 2U;
                const auto rank = mix_f6(game_id.seed ^ (static_cast<std::uint64_t>(ply) << 32) ^
                    (static_cast<std::uint64_t>(cat) << 8) ^ phase);
                buckets[split][cat][side][phase].push_back({std::move(e), rank});
            }
        }
    }

    constexpr std::array<std::array<std::size_t, 3>, 2> quotas{{
        {{32, 96, 128}}, {{16, 48, 64}}
    }};
    constexpr std::array<const char*, 3> names{"in_check", "capture_rich", "quiet"};
    for (std::size_t split = 0; split < 2; ++split) {
        for (std::size_t cat = 0; cat < 3; ++cat) {
            for (std::size_t side = 0; side < 2; ++side) {
                auto& phases = buckets[split][cat][side];
                for (auto& phase : phases)
                    std::sort(phase.begin(), phase.end(), [](const Candidate& a, const Candidate& b) {
                        if (a.rank != b.rank) return a.rank < b.rank;
                        return a.entry.id < b.entry.id;
                    });
                const std::size_t wanted = quotas[split][cat] / 2;
                std::array<std::size_t, 3> offsets{};
                std::vector<Candidate> selected;
                selected.reserve(wanted);
                while (selected.size() < wanted) {
                    bool progressed = false;
                    for (std::size_t phase = 0; phase < 3 && selected.size() < wanted; ++phase) {
                        if (offsets[phase] < phases[phase].size()) {
                            selected.push_back(std::move(phases[phase][offsets[phase]++]));
                            progressed = true;
                        }
                    }
                    if (!progressed)
                        throw std::runtime_error(std::string("F6 quota unavailable for ") +
                            (split == 0 ? "primary/" : "heldout/") + names[cat] +
                            (side == 0 ? "/white" : "/black") + ": " +
                            std::to_string(selected.size()) + "/" + std::to_string(wanted));
                }
                for (std::size_t i = 0; i < selected.size(); ++i) {
                    auto e = std::move(selected[i].entry);
                    e.id = std::string("f6_") + (split == 0 ? "primary_" : "heldout_") +
                        names[cat] + (side == 0 ? "_white_" : "_black_") + std::to_string(i + 1);
                    corpus.entries.push_back(std::move(e));
                }
            }
        }
    }
    std::sort(corpus.entries.begin(), corpus.entries.end(), [](const auto& a, const auto& b) {
        if (a.split != b.split) return a.split < b.split;
        if (a.category != b.category) return a.category < b.category;
        if (a.side_to_move != b.side_to_move) return a.side_to_move < b.side_to_move;
        return a.id < b.id;
    });

    std::string error;
    if (!validate_f6_position_corpus(corpus, {}, &error))
        throw std::runtime_error("Generated F6 corpus failed validation: " + error);
    return corpus;
}

bool validate_f6_position_corpus(const F6PositionCorpus& corpus,
    const std::vector<PositionCorpusEntry>& frozen_f5_entries, std::string* error) {
    const auto fail = [&](const std::string& message) {
        if (error) *error = message;
        return false;
    };
    if (corpus.primary_games.size() != 256 || corpus.heldout_games.size() != 256)
        return fail("F6 source-game inventory must be split 256/256");

    std::vector<F6GameId> expected_inventory;
    expected_inventory.reserve(512);
    for (std::size_t game = 0; game < 512; ++game) {
        expected_inventory.push_back({mix_f6(corpus.master_seed ^
            (static_cast<std::uint64_t>(game) * 0xd6e8feb86659fd93ULL)), game});
    }
    std::sort(expected_inventory.begin(), expected_inventory.end(),
        [&](const F6GameId& a, const F6GameId& b) {
            const auto ka = mix_f6(corpus.master_seed ^ a.seed ^
                (static_cast<std::uint64_t>(a.game_index) * 0x9e3779b97f4a7c15ULL));
            const auto kb = mix_f6(corpus.master_seed ^ b.seed ^
                (static_cast<std::uint64_t>(b.game_index) * 0x9e3779b97f4a7c15ULL));
            return ka != kb ? ka < kb : a.game_index < b.game_index;
        });
    for (std::size_t i = 0; i < 256; ++i) {
        if (!(corpus.primary_games[i] == expected_inventory[i]) ||
            !(corpus.heldout_games[i] == expected_inventory[i + 256]))
            return fail("F6 source-game inventory or deterministic split differs from preregistration");
    }

    std::unordered_set<std::string> primary_ids, heldout_ids;
    const auto game_key = [](const F6GameId& id) {
        return std::to_string(id.seed) + ":" + std::to_string(id.game_index);
    };
    for (const auto& id : corpus.primary_games) primary_ids.insert(game_key(id));
    for (const auto& id : corpus.heldout_games) {
        const auto key = game_key(id);
        if (!heldout_ids.insert(key).second) return fail("duplicate Held-out source-game identifier: " + key);
        if (primary_ids.contains(key)) return fail("Primary/Held-out source-game overlap: " + key);
    }
    if (primary_ids.size() != 256 || heldout_ids.size() != 256)
        return fail("duplicate source-game identifier within a partition");

    if (corpus.entries.size() != 384) return fail("expected exactly 384 F6 positions");
    std::unordered_set<std::string> position_ids, position_keys, f5_keys;
    for (const auto& e : frozen_f5_entries) {
        Position p{};
        if (!parse_fen(e.fen, p)) return fail("invalid F5 FEN during overlap audit: " + e.id);
        f5_keys.insert(identity_f6(p));
    }
    std::array<std::array<std::array<std::size_t, 2>, 3>, 2> counts{};
    for (const auto& e : corpus.entries) {
        if (!position_ids.insert(e.id).second) return fail("duplicate F6 position ID: " + e.id);
        Position p{};
        if (!parse_fen(e.fen, p) || !is_position_legal(p) || generate_legal_moves(p).empty())
            return fail("invalid or terminal F6 position: " + e.id);
        const auto identity = identity_f6(p);
        if (!position_keys.insert(identity).second) return fail("duplicate F6 position identity: " + e.id);
        if (f5_keys.contains(identity)) return fail("F6/F5 position overlap: " + e.id);
        const auto cat = e.category == "in_check" ? 0U : e.category == "capture_rich" ? 1U :
            e.category == "quiet" ? 2U : 3U;
        const auto side = e.side_to_move == "white" ? 0U : e.side_to_move == "black" ? 1U : 2U;
        const auto split = e.split == "primary" ? 0U : e.split == "heldout" ? 1U : 2U;
        if (cat >= 3 || side >= 2 || split >= 2) return fail("unknown F6 metadata: " + e.id);
        if (e.seed == 0 || e.game_index >= 512) return fail("invalid F6 provenance: " + e.id);
        const auto& allowed = split == 0 ? primary_ids : heldout_ids;
        if (!allowed.contains(game_key({e.seed, e.game_index})))
            return fail("F6 position provenance does not belong to its declared partition: " + e.id);
        if (e.in_check != in_check(p, p.side_to_move) ||
            e.in_check != (e.category == "in_check") ||
            e.side_to_move != (p.side_to_move == Color::white ? "white" : "black"))
            return fail("F6 check/side metadata mismatch: " + e.id);
        std::size_t legal_captures = 0;
        for (const Move& m : generate_legal_moves(p))
            if (piece_at(p, m.to) != Piece::none || m.is_en_passant) ++legal_captures;
        if ((e.category == "capture_rich") != (!e.in_check && legal_captures >= 2) ||
            (e.category == "quiet") != (!e.in_check && legal_captures < 2))
            return fail("F6 category definition mismatch: " + e.id);
        ++counts[split][cat][side];
    }
    constexpr std::array<std::array<std::array<std::size_t, 2>, 3>, 2> expected{{
        {{{16,16},{48,48},{64,64}}},
        {{{8,8},{24,24},{32,32}}}
    }};
    if (counts != expected) return fail("F6 split/category/side quotas do not match preregistration");
    return true;
}

} // namespace muse
