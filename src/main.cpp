#include "muse/rules.hpp"
#include "muse/search.hpp"

#include <charconv>
#include <chrono>
#include <cstdint>
#include <fstream>
#include <iostream>
#include <iterator>
#include <string>
#include <string_view>
#include <thread>

namespace {
const char* operating_system() {
#if defined(_WIN32)
    return "windows";
#elif defined(__APPLE__)
    return "macos";
#elif defined(__linux__)
    return "linux";
#else
    return "unknown";
#endif
}

const char* architecture() {
#if defined(__x86_64__) || defined(_M_X64)
    return "x86_64";
#elif defined(__aarch64__) || defined(_M_ARM64)
    return "aarch64";
#elif defined(__i386__) || defined(_M_IX86)
    return "x86";
#else
    return "unknown";
#endif
}

const char* compiler() {
#if defined(__clang__)
    return "Clang " __clang_version__;
#elif defined(__GNUC__)
    return "GCC " __VERSION__;
#elif defined(_MSC_VER)
    return "MSVC";
#else
    return "unknown";
#endif
}

std::string cpu_model() {
#if defined(__linux__)
    std::ifstream input("/proc/cpuinfo");
    std::string line;
    while (std::getline(input, line)) {
        constexpr std::string_view key = "model name";
        if (line.compare(0, key.size(), key) == 0) {
            const auto colon = line.find(':');
            if (colon != std::string::npos) {
                const auto first = line.find_first_not_of(" \t", colon + 1);
                return first == std::string::npos ? "unknown" : line.substr(first);
            }
        }
    }
#endif
    return "unknown";
}

std::string square_name(muse::Square square) {
    if (square >= 64) return "??";
    std::string name;
    name += static_cast<char>('a' + muse::file_of(square));
    name += static_cast<char>('1' + muse::rank_of(square));
    return name;
}

std::string move_name(const muse::Move& move) {
    std::string name = square_name(move.from) + square_name(move.to);
    if (move.is_promotion) {
        constexpr char promotion_chars[] = {'p', 'n', 'b', 'r', 'q', 'k'};
        name += promotion_chars[static_cast<std::size_t>(move.promotion)];
    }
    return name;
}

std::string runtime_environment() {
#if defined(__linux__)
    {
        std::ifstream marker("/run/systemd/container");
        std::string value;
        if (std::getline(marker, value) && !value.empty()) return value;
    }

    // Absence of a marker is not proof that this is a bare-metal host.
    {
        std::ifstream cgroup("/proc/1/cgroup");
        std::string contents((std::istreambuf_iterator<char>(cgroup)),
                             std::istreambuf_iterator<char>());
        if (contents.find("kubepods") != std::string::npos) return "kubernetes";
        if (contents.find("docker") != std::string::npos ||
            contents.find("containerd") != std::string::npos) return "container";
        if (contents.find("lxc") != std::string::npos) return "lxc";
    }
#endif
    return "unknown";
}

void print_environment() {
    std::cout << "operating_system=" << operating_system() << '\n'
              << "architecture=" << architecture() << '\n'
              << "compiler=" << compiler() << '\n'
              << "cpu_model=" << cpu_model() << '\n'
#ifdef MUSE_BUILD_TYPE
              << "build_type=" << MUSE_BUILD_TYPE << '\n'
#else
              << "build_type=unknown\n"
#endif
#ifdef MUSE_GIT_COMMIT
              << "commit=" << MUSE_GIT_COMMIT << '\n'
#else
              << "commit=unknown\n"
#endif
              << "hardware_threads=" << std::thread::hardware_concurrency() << '\n'
              << "device=CPU\n"
              << "gpu_name=not_used\n"
              << "cuda_available=false\n"
              << "runtime_environment=" << runtime_environment() << '\n';
}

void print_usage(const char* executable) {
    std::cout << "MUSE CHESS ENGINE\n"
              << "Usage:\n"
              << "  " << executable << " --perft <depth>\n"
              << "  " << executable << " --search <depth> [--evaluator material|material-pawn]\n";
}

bool parse_depth(const char* text, int& depth, int maximum) {
    const std::string_view value(text);
    const auto parsed = std::from_chars(value.data(), value.data() + value.size(), depth);
    return parsed.ec == std::errc{} && parsed.ptr == value.data() + value.size() &&
           depth >= 1 && depth <= maximum;
}
}

int main(int argc, char** argv) {
    if (argc == 1) {
        print_usage(argv[0]);
        return 0;
    }

    const std::string_view command(argv[1]);
    if (command == "--perft") {
        if (argc != 3) {
            print_usage(argv[0]);
            return 2;
        }
        int depth = 0;
        if (!parse_depth(argv[2], depth, 10)) {
            std::cerr << "Perft depth must be an integer from 1 to 10.\n";
            return 2;
        }
        auto position = muse::starting_position();
        const auto start = std::chrono::steady_clock::now();
        const std::uint64_t nodes = muse::perft(position, depth);
        const auto elapsed = std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count();
        std::cout << "benchmark=perft\nposition=starting_position\ndepth=" << depth
                  << "\nnodes=" << nodes << "\nelapsed_seconds=" << elapsed
                  << "\nnodes_per_second=" << (elapsed > 0.0 ? static_cast<double>(nodes) / elapsed : 0.0)
                  << '\n';
        print_environment();
        return 0;
    }

    if (command == "--search") {
        if (argc != 3 && argc != 5) {
            print_usage(argv[0]);
            return 2;
        }

        int depth = 0;
        if (!parse_depth(argv[2], depth, muse::max_search_ply - 1)) {
            std::cerr << "Search depth must be an integer from 1 to 127.\n";
            return 2;
        }

        std::string_view evaluator_name = "material";
        if (argc == 5) {
            if (std::string_view(argv[3]) != "--evaluator") {
                print_usage(argv[0]);
                return 2;
            }
            evaluator_name = argv[4];
            if (evaluator_name != "material" && evaluator_name != "material-pawn") {
                std::cerr << "Evaluator must be 'material' or 'material-pawn'.\n";
                return 2;
            }
        }

        auto position = muse::starting_position();
        muse::MaterialEvaluator material_evaluator;
        muse::MaterialPawnEvaluator material_pawn_evaluator;
        const muse::Evaluator& evaluator =
            evaluator_name == "material-pawn"
                ? static_cast<const muse::Evaluator&>(material_pawn_evaluator)
                : static_cast<const muse::Evaluator&>(material_evaluator);

        const auto result = muse::search(position, evaluator, {.max_depth = depth});
        const double seconds = std::chrono::duration<double>(result.elapsed).count();
        const double elapsed_ms = static_cast<double>(result.elapsed.count()) / 1'000'000.0;
        const double nps = seconds > 0.0 ? static_cast<double>(result.nodes) / seconds : 0.0;
        std::cout << "benchmark=search\nposition=starting_position\n"
                  << "evaluator=" << evaluator_name << '\n'
                  << "requested_depth=" << depth << '\n'
                  << "completed_depth=" << result.completed_depth << '\n'
                  << "nodes=" << result.nodes << '\n'
                  << "elapsed_ms=" << elapsed_ms << '\n'
                  << "elapsed_ns=" << result.elapsed.count() << '\n'
                  << "nodes_per_second=" << nps << '\n'
                  << "stop_reason=" << muse::to_string(result.stop_reason) << '\n'
                  << "root_score=" << result.score << '\n'
                  << "best_move=" << (result.best_move ? move_name(*result.best_move) : "none") << '\n';
        print_environment();
        return 0;
    }

    print_usage(argv[0]);
    return 2;
}
