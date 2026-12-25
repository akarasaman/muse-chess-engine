#pragma once

#include "muse/rules.hpp"

#include <cstddef>
#include <optional>
#include <vector>

namespace muse {

enum class GameEndReason {
    ongoing,
    checkmate,
    stalemate,
    threefold_repetition,
    fifty_move_rule,
    insufficient_material,
    ply_limit
};

struct GameAdjudication {
    GameEndReason reason{GameEndReason::ongoing};
    std::optional<Color> winner{};

    [[nodiscard]] constexpr bool terminal() const noexcept {
        return reason != GameEndReason::ongoing;
    }
};

class GameHistory {
public:
    explicit GameHistory(const Position& initial_position);
    void record(const Position& position);
    [[nodiscard]] std::size_t occurrences(const Position& position) const noexcept;
    // Returned indices are plies from the initial position (initial position = ply 0).
    [[nodiscard]] std::vector<std::size_t> matching_plies(const Position& position) const;
    [[nodiscard]] std::optional<std::size_t> cycle_length(const Position& position) const;
    [[nodiscard]] const std::vector<Position>& positions() const noexcept;
private:
    std::vector<Position> positions_;
};

// Experimental engine-match policy. Threefold repetition and 50 moves are
// treated as draw claims. En-passant state is compared exactly, conservatively.
// Insufficient material is limited to K vs K, K+B vs K, and K+N vs K.
[[nodiscard]] GameAdjudication adjudicate_game(
    const Position& position, const GameHistory& history,
    bool ply_limit_reached = false);
[[nodiscard]] const char* to_string(GameEndReason reason) noexcept;

} // namespace muse
