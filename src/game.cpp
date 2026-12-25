#include "muse/game.hpp"

#include <algorithm>
#include <bit>

namespace muse {
namespace {

bool same_repetition_position(const Position& lhs, const Position& rhs) noexcept {
    return lhs.pieces == rhs.pieces &&
           lhs.side_to_move == rhs.side_to_move &&
           lhs.castling == rhs.castling &&
           lhs.en_passant_square == rhs.en_passant_square;
}

bool insufficient_material(const Position& position) noexcept {
    const Bitboard pawns = position.pieces[0][0] | position.pieces[1][0];
    const Bitboard rooks = position.pieces[0][3] | position.pieces[1][3];
    const Bitboard queens = position.pieces[0][4] | position.pieces[1][4];
    if (pawns != 0 || rooks != 0 || queens != 0) return false;
    const int knights = std::popcount(position.pieces[0][1]) +
                        std::popcount(position.pieces[1][1]);
    const int bishops = std::popcount(position.pieces[0][2]) +
                        std::popcount(position.pieces[1][2]);
    return knights + bishops <= 1;
}

} // namespace

GameHistory::GameHistory(const Position& initial_position) {
    positions_.push_back(initial_position);
}

void GameHistory::record(const Position& position) {
    positions_.push_back(position);
}

std::size_t GameHistory::occurrences(const Position& position) const noexcept {
    return static_cast<std::size_t>(std::count_if(
        positions_.begin(), positions_.end(),
        [&position](const Position& candidate) {
            return same_repetition_position(candidate, position);
        }));
}

std::vector<std::size_t> GameHistory::matching_plies(const Position& position) const {
    std::vector<std::size_t> result;
    for (std::size_t ply = 0; ply < positions_.size(); ++ply) {
        if (same_repetition_position(positions_[ply], position)) {
            result.push_back(ply);
        }
    }
    return result;
}

std::optional<std::size_t> GameHistory::cycle_length(const Position& position) const {
    const auto matches = matching_plies(position);
    if (matches.empty()) return std::nullopt;
    const std::size_t current_ply = positions_.size() - 1;
    if (matches.back() == current_ply) {
        if (matches.size() < 2) return std::nullopt;
        return current_ply - matches[matches.size() - 2];
    }
    return current_ply - matches.back();
}

const std::vector<Position>& GameHistory::positions() const noexcept {
    return positions_;
}

GameAdjudication adjudicate_game(const Position& position,
                                  const GameHistory& history,
                                  bool ply_limit_reached) {
    Position legal_position = position;
    const auto legal_moves = generate_legal_moves(legal_position);
    if (legal_moves.empty()) {
        if (in_check(position, position.side_to_move)) {
            return {GameEndReason::checkmate, opposite(position.side_to_move)};
        }
        return {GameEndReason::stalemate, std::nullopt};
    }
    if (insufficient_material(position)) {
        return {GameEndReason::insufficient_material, std::nullopt};
    }
    if (history.occurrences(position) >= 3) {
        return {GameEndReason::threefold_repetition, std::nullopt};
    }
    if (position.halfmove_clock >= 100) {
        return {GameEndReason::fifty_move_rule, std::nullopt};
    }
    if (ply_limit_reached) {
        return {GameEndReason::ply_limit, std::nullopt};
    }
    return {};
}

const char* to_string(GameEndReason reason) noexcept {
    switch (reason) {
        case GameEndReason::ongoing: return "ongoing";
        case GameEndReason::checkmate: return "checkmate";
        case GameEndReason::stalemate: return "stalemate";
        case GameEndReason::threefold_repetition: return "threefold_repetition";
        case GameEndReason::fifty_move_rule: return "fifty_move_rule";
        case GameEndReason::insufficient_material: return "insufficient_material";
        case GameEndReason::ply_limit: return "ply_limit";
    }
    return "unknown";
}

} // namespace muse
