#include "muse/rules.hpp"

#include <charconv>
#include <chrono>
#include <cstdint>
#include <iostream>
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

void print_usage(const char* executable) {
    std::cout << "MUSE CHESS ENGINE Phase 0\\n"
              << "Usage: " << executable << " --perft <depth>\\n"
              << "Runs starting-position Perft and reports runtime throughput.\\n";
}
}

int main(int argc, char** argv) {
    if (argc != 3 || std::string_view(argv[1]) != "--perft") {
        print_usage(argv[0]);
        return argc == 1 ? 0 : 2;
    }

    int depth = 0;
    const std::string_view depth_text(argv[2]);
    const auto parsed = std::from_chars(depth_text.data(), depth_text.data() + depth_text.size(), depth);
    if (parsed.ec != std::errc{} || parsed.ptr != depth_text.data() + depth_text.size() || depth < 1 || depth > 10) {
        std::cerr << "Depth must be an integer from 1 to 10.\\n";
        return 2;
    }

    muse::Position position = muse::starting_position();
    const auto start = std::chrono::steady_clock::now();
    const std::uint64_t nodes = muse::perft(position, depth);
    const auto stop = std::chrono::steady_clock::now();
    const double seconds = std::chrono::duration<double>(stop - start).count();
    const double nps = seconds > 0.0 ? static_cast<double>(nodes) / seconds : 0.0;

    std::cout << "benchmark=perft\\n"
              << "position=starting_position\\n"
              << "depth=" << depth << '\\n'
              << "nodes=" << nodes << '\\n'
              << "elapsed_seconds=" << seconds << '\\n'
              << "nodes_per_second=" << nps << '\\n'
              << "operating_system=" << operating_system() << '\\n'
              << "architecture=" << architecture() << '\\n'
              << "compiler=" << compiler() << '\\n'
#ifdef MUSE_BUILD_TYPE
              << "build_type=" << MUSE_BUILD_TYPE << '\\n'
#else
              << "build_type=unknown\\n"
#endif
              << "hardware_threads=" << std::thread::hardware_concurrency() << '\\n'
              << "device=CPU\\n"
              << "gpu_name=not_used\\n"
              << "cuda_available=false\\n"
              << "runtime_environment=host_runtime\\n";
    return 0;
}
