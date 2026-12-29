#include "muse/search.hpp"

#include <cstdlib>
#include <iostream>

namespace {
void check(bool condition, const char* message) {
    if (!condition) {
        std::cerr << "FAIL: " << message << '\n';
        std::exit(EXIT_FAILURE);
    }
}
}

int main() {
    muse::MaterialEvaluator evaluator;
    const char* fixtures[] = {
        "q3k3/8/8/8/8/8/8/R3K3 w - - 0 1",
        "r6k/q7/8/8/8/8/R7/7K w - - 0 1",
        "4k3/8/8/3pP3/8/8/8/4K3 w - d6 0 1",
        "7k/P7/8/8/8/8/8/7K b - - 0 1",
        "1r5k/P7/8/8/8/8/8/7K b - - 0 1",
        "8/8/8/8/3Q4/8/8/k1K5 b - - 0 1",
        "7k/8/5KQ1/8/8/8/8/8 w - - 0 1",
        "4k3/8/8/8/8/8/4P3/4K3 w - - 0 1"
    };

    for (const char* fen : fixtures) {
        muse::Position baseline_position{};
        check(muse::parse_fen(fen, baseline_position), "tactical fixture FEN parses");
        check(muse::is_position_legal(baseline_position), "tactical fixture is structurally legal");
        const muse::Position original = baseline_position;
        muse::Position qs_position = baseline_position;

        muse::SearchLimits baseline_limits;
        baseline_limits.max_depth = 2;
        baseline_limits.node_limit = 5'000;
        muse::SearchLimits qs_limits = baseline_limits;
        qs_limits.quiescence_search = true;

        const auto baseline = muse::search(baseline_position, evaluator, baseline_limits);
        const auto quiescence = muse::search(qs_position, evaluator, qs_limits);
        check(baseline_position == original && qs_position == original,
              "both search modes restore every root position field");
        check(baseline.terminal == quiescence.terminal,
              "QS mode preserves root terminal classification");
        check(baseline.nodes > 0 && quiescence.nodes > 0,
              "both comparison modes count root nodes");
        check(baseline.quiescence_nodes == 0,
              "baseline comparison has no quiescence nodes");
        check(quiescence.quiescence_nodes <= quiescence.nodes,
              "quiescence node count is included in total node count");
        check(quiescence.nodes <= qs_limits.node_limit,
              "QS comparison respects the shared node budget");
    }

    std::cout << "Tactical comparison search tests passed\n";
    return EXIT_SUCCESS;
}
