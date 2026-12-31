#include "muse/match.hpp"
#include "muse/rules.hpp"
#include "muse/search.hpp"
#include "muse/tactical_fixtures.hpp"
#include "muse/long_exchange_fixtures.hpp"
#include "muse/heldout_exchange_fixtures.hpp"
#include "muse/position_corpus.hpp"
#include "muse/f5_position_corpus.hpp"
#include "muse/f6_position_corpus.hpp"
#include "muse/f6_position_corpus_io.hpp"

#include <charconv>
#include <chrono>
#include <cstdint>
#include <fstream>
#include <iostream>
#include <iterator>
#include <map>
#include <set>
#include <string>
#include <string_view>
#include <stdexcept>
#include <thread>
#include <vector>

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

void append_audit_metadata(const muse::MatchConfig& config,
                           double games_per_minute) {
    const auto append = [&](const std::string& path, const char* event_name) {
        if (path.empty()) return;
        std::ofstream output(path, std::ios::out | std::ios::app);
        if (!output) throw std::runtime_error("Unable to append audit run metadata");
        output << "{\"event\":\"" << event_name << "\""
               << ",\"operating_system\":\"" << operating_system() << "\""
               << ",\"architecture\":\"" << architecture() << "\""
               << ",\"compiler\":\"" << compiler() << "\""
               << ",\"cpu_model\":\"" << cpu_model() << "\""
#ifdef MUSE_BUILD_TYPE
               << ",\"build_type\":\"" << MUSE_BUILD_TYPE << "\""
#else
               << ",\"build_type\":\"unknown\""
#endif
#ifdef MUSE_GIT_COMMIT
               << ",\"commit\":\"" << MUSE_GIT_COMMIT << "\""
#else
               << ",\"commit\":\"unknown\""
#endif
               << ",\"hardware_threads\":" << std::thread::hardware_concurrency()
               << ",\"device\":\"CPU\""
               << ",\"gpu_name\":\"not_used\""
               << ",\"cuda_available\":false"
               << ",\"runtime_environment\":\"" << runtime_environment() << "\""
               << ",\"quiescence_search\":" << (config.quiescence_search || config.paired_qs_comparison ? "true" : "false")
               << ",\"quiescence_max_noncheck_plies\":" << (config.paired_qs_comparison ? config.bounded_qs_cap : config.quiescence_max_noncheck_plies)
               << ",\"paired_qs_comparison\":" << (config.paired_qs_comparison ? "true" : "false")
               << ",\"comparison_evaluator\":\"" << (config.paired_qs_comparison ? config.comparison_evaluator : "legacy") << "\""
               << ",\"bounded_qs_cap\":" << (config.paired_qs_comparison ? config.bounded_qs_cap : 0)
               << ",\"node_limit_per_move\":" << config.node_limit_per_move
               << ",\"max_plies\":" << config.max_plies
               << ",\"pairs\":" << config.pairs
               << ",\"search_depth_limit\":" << config.search_depth_limit
               << ",\"search_mode\":\""
               << (config.history_aware_search ? "history_aware" : "baseline") << "\""
               << ",\"games_per_minute\":" << games_per_minute
               << ",\"games_per_minute_including_diagnostics\":" << games_per_minute
               << "}\n";
        output.flush();
        if (!output) throw std::runtime_error("Failed writing audit run metadata");
    };
    append(config.audit_jsonl_path, "run_metadata");
    append(config.candidate_audit_jsonl_path, "candidate_run_metadata");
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




struct OwnedPositionFixture {
    std::string id, category, fen, rationale, exchange_line;
    std::string split, phase, side_to_move, material;
    std::uint64_t seed{0};
    std::size_t game_index{0}, ply{0};
    bool in_check{false};
};

std::vector<std::string> split_tabs(const std::string& line) {
    std::vector<std::string> fields;
    std::size_t start = 0;
    while (true) {
        const std::size_t end = line.find('\t', start);
        fields.push_back(line.substr(start, end == std::string::npos
            ? std::string::npos : end - start));
        if (end == std::string::npos) break;
        start = end + 1;
    }
    return fields;
}

bool parse_u64_field(const std::string& text, std::uint64_t& value) {
    const auto parsed = std::from_chars(text.data(), text.data() + text.size(), value);
    return parsed.ec == std::errc{} && parsed.ptr == text.data() + text.size();
}

std::vector<OwnedPositionFixture> load_f4_corpus(const std::string& path) {
    std::ifstream input(path);
    if (!input) throw std::runtime_error("Unable to open F4 corpus: " + path);
    std::string line;
    const std::string expected =
        "split\tid\tcategory\tphase\tseed\tgame_index\tply\tside_to_move\tin_check\tmaterial\tfen";
    if (!std::getline(input, line) || line != expected)
        throw std::runtime_error("F4 corpus header does not match schema v1");
    std::vector<OwnedPositionFixture> fixtures;
    std::vector<muse::PositionCorpusEntry> validation_entries;
    while (std::getline(input, line)) {
        if (line.empty()) continue;
        const auto fields = split_tabs(line);
        if (fields.size() != 11) throw std::runtime_error("Malformed F4 corpus row");
        std::uint64_t seed = 0, game_index = 0, ply = 0;
        if (!parse_u64_field(fields[4], seed) ||
            !parse_u64_field(fields[5], game_index) ||
            !parse_u64_field(fields[6], ply) ||
            (fields[8] != "true" && fields[8] != "false"))
            throw std::runtime_error("Malformed F4 corpus numeric/boolean metadata");
        OwnedPositionFixture fixture;
        fixture.split = fields[0];
        fixture.id = fields[1];
        fixture.category = fields[2];
        fixture.phase = fields[3];
        fixture.seed = seed;
        fixture.game_index = static_cast<std::size_t>(game_index);
        fixture.ply = static_cast<std::size_t>(ply);
        fixture.side_to_move = fields[7];
        fixture.in_check = fields[8] == "true";
        fixture.material = fields[9];
        fixture.fen = fields[10];
        fixture.rationale = "seed=" + fields[4] + ",game=" + fields[5] +
            ",ply=" + fields[6] + ",phase=" + fields[3];
        validation_entries.push_back({
            fixture.id, fixture.split, fixture.category, fixture.phase,
            fixture.seed, fixture.game_index, fixture.ply, fixture.side_to_move,
            fixture.in_check, fixture.material, fixture.fen});
        fixtures.push_back(std::move(fixture));
    }
    std::string error;
    if (!muse::validate_f4_position_corpus(validation_entries, &error))
        throw std::runtime_error("F4 corpus validation failed: " + error);
    return fixtures;
}

void write_f4_corpus(const std::string& path) {
    const auto entries = muse::generate_f4_position_corpus();
    std::ofstream output(path, std::ios::out | std::ios::trunc);
    if (!output) throw std::runtime_error("Unable to create F4 corpus: " + path);
    output << "split\tid\tcategory\tphase\tseed\tgame_index\tply\tside_to_move\tin_check\tmaterial\tfen\n";
    for (const auto& entry : entries) {
        output << entry.split << '\t' << entry.id << '\t' << entry.category
               << '\t' << entry.phase << '\t' << entry.seed
               << '\t' << entry.game_index << '\t' << entry.ply
               << '\t' << entry.side_to_move << '\t'
               << (entry.in_check ? "true" : "false") << '\t'
               << entry.material << '\t' << entry.fen << '\n';
    }
    output.flush();
    if (!output) throw std::runtime_error("Failed writing F4 corpus");
    std::cout << "corpus_path=" << path << '\n'
              << "positions=" << entries.size() << '\n'
              << "primary_positions=128\nheldout_positions=64\n"
              << "master_seed=20261228\ngames=64\nmax_plies=180\n";
}


std::vector<OwnedPositionFixture> load_f5_corpus(const std::string& path) {
    std::ifstream input(path);
    if (!input) throw std::runtime_error("Unable to open F5 corpus: " + path);
    std::string line;
    const std::string header = "split\tid\tcategory\tphase\tseed\tgame_index\tply\tside_to_move\tin_check\tmaterial\tfen";
    if (!std::getline(input,line) || line!=header) throw std::runtime_error("F5 corpus header mismatch");
    std::vector<OwnedPositionFixture> fixtures; std::vector<muse::PositionCorpusEntry> entries;
    while(std::getline(input,line)) { if(line.empty())continue; const auto f=split_tabs(line);
        if(f.size()!=11)throw std::runtime_error("Malformed F5 corpus row");
        std::uint64_t seed=0,game=0,ply=0;
        if(!parse_u64_field(f[4],seed)||!parse_u64_field(f[5],game)||!parse_u64_field(f[6],ply)||
           (f[8]!="true"&&f[8]!="false"))throw std::runtime_error("Malformed F5 metadata");
        OwnedPositionFixture x; x.split=f[0];x.id=f[1];x.category=f[2];x.phase=f[3];
        x.seed=seed;x.game_index=static_cast<std::size_t>(game);x.ply=static_cast<std::size_t>(ply);
        x.side_to_move=f[7];x.in_check=f[8]=="true";x.material=f[9];x.fen=f[10];
        x.rationale="seed="+f[4]+",game="+f[5]+",ply="+f[6]+",phase="+f[3];
        entries.push_back({x.id,x.split,x.category,x.phase,x.seed,x.game_index,x.ply,x.side_to_move,x.in_check,x.material,x.fen});
        fixtures.push_back(std::move(x));
    }
    std::string error; const auto f4=muse::generate_f4_position_corpus();
    if(!muse::validate_f5_position_corpus(entries,f4,&error))throw std::runtime_error("F5 corpus validation failed: "+error);
    return fixtures;
}

std::vector<OwnedPositionFixture> load_f6_corpus(const std::string& path) {
    std::ifstream input(path);
    if (!input) throw std::runtime_error("Unable to open F6 corpus: " + path);
    std::string line;
    const std::string header =
        "id\tsplit\tcategory\tphase\tseed\tgame_index\tply\tside_to_move\tin_check\tmaterial\tfen";
    if (!std::getline(input, line) || line != header)
        throw std::runtime_error("F6 corpus header mismatch");
    std::vector<OwnedPositionFixture> fixtures;
    std::set<std::string> ids;
    std::map<std::pair<std::uint64_t, std::size_t>, std::string> source_splits;
    std::map<std::pair<std::string, std::string>, std::size_t> quotas;
    std::map<std::string, std::size_t> split_counts;
    while (std::getline(input, line)) {
        if (line.empty()) continue;
        const auto fields = split_tabs(line);
        if (fields.size() != 11) throw std::runtime_error("Malformed F6 corpus row");
        std::uint64_t seed = 0, game = 0, ply = 0;
        if (!parse_u64_field(fields[4], seed) || !parse_u64_field(fields[5], game) ||
            !parse_u64_field(fields[6], ply) ||
            (fields[8] != "true" && fields[8] != "false") ||
            (fields[1] != "primary" && fields[1] != "heldout") ||
            (fields[7] != "white" && fields[7] != "black"))
            throw std::runtime_error("Malformed F6 numeric or categorical metadata");
        if (!ids.insert(fields[0]).second)
            throw std::runtime_error("Duplicate F6 position ID");
        const auto source = std::make_pair(seed, static_cast<std::size_t>(game));
        const auto [it, inserted] = source_splits.emplace(source, fields[1]);
        if (!inserted && it->second != fields[1])
            throw std::runtime_error("F6 source game appears in both partitions");
        OwnedPositionFixture x;
        x.id = fields[0]; x.split = fields[1]; x.category = fields[2]; x.phase = fields[3];
        x.seed = seed; x.game_index = static_cast<std::size_t>(game);
        x.ply = static_cast<std::size_t>(ply); x.side_to_move = fields[7];
        x.in_check = fields[8] == "true"; x.material = fields[9]; x.fen = fields[10];
        muse::Position parsed{};
        if (!muse::parse_fen(x.fen, parsed) || !muse::is_position_legal(parsed))
            throw std::runtime_error("Invalid F6 FEN: " + x.id);
        ++split_counts[x.split];
        ++quotas[{x.split + ":" + x.category, x.side_to_move}];
        fixtures.push_back(std::move(x));
    }
    if (fixtures.size() != 384 || split_counts["primary"] != 256 ||
        split_counts["heldout"] != 128)
        throw std::runtime_error("F6 corpus must contain exactly 256 Primary and 128 Held-out roots");
    const std::map<std::pair<std::string, std::string>, std::size_t> expected{
        {{"primary:in_check","white"},16},{{"primary:in_check","black"},16},
        {{"primary:capture_rich","white"},48},{{"primary:capture_rich","black"},48},
        {{"primary:quiet","white"},64},{{"primary:quiet","black"},64},
        {{"heldout:in_check","white"},8},{{"heldout:in_check","black"},8},
        {{"heldout:capture_rich","white"},24},{{"heldout:capture_rich","black"},24},
        {{"heldout:quiet","white"},32},{{"heldout:quiet","black"},32}
    };
    if (quotas != expected) throw std::runtime_error("F6 category-by-side quota matrix mismatch");
    return fixtures;
}

void write_f5_corpus(const std::string& path) {
    const auto entries=muse::generate_f5_position_corpus();
    std::ofstream out(path,std::ios::out|std::ios::trunc);
    if(!out)throw std::runtime_error("Unable to create F5 corpus: "+path);
    out<<"split\tid\tcategory\tphase\tseed\tgame_index\tply\tside_to_move\tin_check\tmaterial\tfen\n";
    for(const auto&e:entries)out<<e.split<<'\t'<<e.id<<'\t'<<e.category<<'\t'<<e.phase<<'\t'<<e.seed<<'\t'<<e.game_index<<'\t'<<e.ply<<'\t'<<e.side_to_move<<'\t'<<(e.in_check?"true":"false")<<'\t'<<e.material<<'\t'<<e.fen<<'\n';
    out.flush();if(!out)throw std::runtime_error("Failed writing F5 corpus");
    std::cout<<"corpus_path="<<path<<"\npositions=384\nprimary_positions=256\nheldout_positions=128\nmaster_seed=20261229\ngames=256\nmax_plies=180\nside_to_move_balance=exact_within_each_split_and_category\n";
}

bool parse_positive_u64(const char* text, std::uint64_t& value);

template <typename FixtureArray>
void run_tactical_suite(const FixtureArray& fixtures, std::string_view suite_name,
                        int depth, std::uint64_t node_limit,
                        std::uint64_t time_limit_ms,
                        int bounded_noncheck_plies,
                        std::string_view evaluator_name,
                        const std::string& jsonl_path) {
    muse::MaterialEvaluator material;
    muse::MaterialPawnEvaluator material_pawn;
    const muse::Evaluator& evaluator =
        evaluator_name == "material-pawn"
            ? static_cast<const muse::Evaluator&>(material_pawn)
            : static_cast<const muse::Evaluator&>(material);

    std::ofstream jsonl;
    if (!jsonl_path.empty()) {
        jsonl.open(jsonl_path, std::ios::out | std::ios::trunc);
        if (!jsonl) throw std::runtime_error("Unable to create tactical comparison JSONL");
        jsonl << "{\"event\":\"run_metadata\",\"suite_version\":4"
              << ",\"suite_name\":\"" << suite_name << "\""
              << ",\"evaluator\":\"" << evaluator_name << "\""
              << ",\"requested_depth\":" << depth
              << ",\"node_limit\":" << node_limit
              << ",\"time_limit_ms\":" << time_limit_ms
              << ",\"bounded_noncheck_plies\":" << bounded_noncheck_plies
              << ",\"position_count\":" << fixtures.size()
              << ",\"device\":\"CPU\",\"gpu_name\":\"not_used\""
              << ",\"cuda_available\":false"
              << ",\"runtime_environment\":\"" << runtime_environment() << "\""
              << ",\"games_per_minute\":null"
              << ",\"games_per_minute_note\":\"not_applicable_position_suite\""
              << ",\"variants\":[\"qs_off\",\"full_qs\",\"bounded_qs\"]}\n";
    }

    std::size_t full_move_changes = 0;
    std::size_t full_score_changes = 0;
    std::size_t bounded_vs_full_move_changes = 0;
    std::size_t bounded_vs_full_score_changes = 0;
    std::uint64_t total_full_nodes = 0;
    std::uint64_t total_bounded_nodes = 0;
    std::uint64_t total_full_qs_nodes = 0;
    std::uint64_t total_bounded_qs_nodes = 0;
    std::uint64_t total_bounded_cap_hits = 0;

    const auto write_metrics = [](std::ostream& out, const muse::SearchResult& result) {
        const double seconds = static_cast<double>(result.elapsed.count()) / 1'000'000'000.0;
        const double nps = seconds > 0.0 ? static_cast<double>(result.nodes) / seconds : 0.0;
        out << "{\"best_move\":\"" << (result.best_move ? move_name(*result.best_move) : "none") << "\""
            << ",\"score\":" << result.score
            << ",\"completed_depth\":" << result.completed_depth
            << ",\"stop_reason\":\"" << muse::to_string(result.stop_reason) << "\""
            << ",\"nodes\":" << result.nodes
            << ",\"quiescence_nodes\":" << result.quiescence_nodes
            << ",\"quiescence_cap_hits\":" << result.quiescence_cap_hits
            << ",\"elapsed_ns\":" << result.elapsed.count()
            << ",\"nps\":" << nps
            << ",\"terminal\":" << (result.terminal ? "true" : "false") << "}";
    };

    for (const auto& fixture : fixtures) {
        muse::Position baseline_position{};
        if (!muse::parse_fen(std::string(fixture.fen), baseline_position) ||
            !muse::is_position_legal(baseline_position)) {
            throw std::runtime_error(std::string("Invalid tactical fixture: ") + std::string(fixture.id));
        }
        const muse::Position original = baseline_position;
        muse::Position full_position = original;
        muse::Position bounded_position = original;

        muse::SearchLimits baseline_limits;
        baseline_limits.quiescence_search = false;
        baseline_limits.max_depth = depth;
        baseline_limits.node_limit = node_limit;
        baseline_limits.time_limit = std::chrono::milliseconds{
            static_cast<std::chrono::milliseconds::rep>(time_limit_ms)};
        muse::SearchLimits full_limits = baseline_limits;
        full_limits.quiescence_search = true;
        full_limits.quiescence_max_noncheck_plies = 0;
        muse::SearchLimits bounded_limits = full_limits;
        bounded_limits.quiescence_max_noncheck_plies = bounded_noncheck_plies;

        const auto baseline = muse::search(baseline_position, evaluator, baseline_limits);
        const auto full = muse::search(full_position, evaluator, full_limits);
        const auto bounded = muse::search(bounded_position, evaluator, bounded_limits);
        if (!(baseline_position == original) || !(full_position == original) ||
            !(bounded_position == original)) {
            throw std::runtime_error(std::string("Search failed to restore fixture: ") + std::string(fixture.id));
        }
        if (baseline.terminal != full.terminal || baseline.terminal != bounded.terminal) {
            throw std::runtime_error(std::string("Terminal classification differs by QS mode: ") + std::string(fixture.id));
        }

        const std::string baseline_move = baseline.best_move ? move_name(*baseline.best_move) : "none";
        const std::string full_move = full.best_move ? move_name(*full.best_move) : "none";
        const std::string bounded_move = bounded.best_move ? move_name(*bounded.best_move) : "none";
        const bool full_move_changed = baseline_move != full_move;
        const bool full_score_changed = baseline.score != full.score;
        const bool bounded_move_changed = full_move != bounded_move;
        const bool bounded_score_changed = full.score != bounded.score;
        if (full_move_changed) ++full_move_changes;
        if (full_score_changed) ++full_score_changes;
        if (bounded_move_changed) ++bounded_vs_full_move_changes;
        if (bounded_score_changed) ++bounded_vs_full_score_changes;
        total_full_nodes += full.nodes;
        total_bounded_nodes += bounded.nodes;
        total_full_qs_nodes += full.quiescence_nodes;
        total_bounded_qs_nodes += bounded.quiescence_nodes;
        total_bounded_cap_hits += bounded.quiescence_cap_hits;

        if (jsonl) {
            jsonl << "{\"event\":\"position_comparison\""
                  << ",\"position_id\":\"" << fixture.id << "\""
                  << ",\"category\":\"" << fixture.category << "\""
                  << ",\"rationale\":\"" << fixture.rationale << "\""
                  << ",\"exchange_line\":\"" << fixture.exchange_line << "\""
                  << ",\"fen\":\"" << fixture.fen << "\"";
            if constexpr (requires { fixture.seed; fixture.split; fixture.phase; }) {
                jsonl << ",\"split\":\"" << fixture.split << "\""
                      << ",\"phase\":\"" << fixture.phase << "\""
                      << ",\"seed\":" << fixture.seed
                      << ",\"game_index\":" << fixture.game_index
                      << ",\"source_ply\":" << fixture.ply
                      << ",\"source_side_to_move\":\"" << fixture.side_to_move << "\""
                      << ",\"source_in_check\":" << (fixture.in_check ? "true" : "false")
                      << ",\"material_summary\":\"" << fixture.material << "\"";
            }
            jsonl << ",\"side_to_move\":\""
                  << (original.side_to_move == muse::Color::white ? "white" : "black") << "\""
                  << ",\"evaluator\":\"" << evaluator_name << "\""
                  << ",\"qs_off\":";
            write_metrics(jsonl, baseline);
            jsonl << ",\"full_qs\":";
            write_metrics(jsonl, full);
            jsonl << ",\"bounded_qs\":";
            write_metrics(jsonl, bounded);
            jsonl << ",\"full_qs_move_changed\":" << (full_move_changed ? "true" : "false")
                  << ",\"full_qs_score_changed\":" << (full_score_changed ? "true" : "false")
                  << ",\"bounded_vs_full_move_changed\":" << (bounded_move_changed ? "true" : "false")
                  << ",\"bounded_vs_full_score_changed\":" << (bounded_score_changed ? "true" : "false")
                  << ",\"position_restored\":true}\n";
            jsonl.flush();
            if (!jsonl) throw std::runtime_error("Failed writing bounded tactical comparison JSONL");
        }
    }

    std::cout << "benchmark=bounded_tactical_position_comparison\n"
              << "suite_version=4\n"
              << "suite_name=" << suite_name << '\n'
              << "positions=" << fixtures.size() << '\n'
              << "evaluator=" << evaluator_name << '\n'
              << "requested_depth=" << depth << '\n'
              << "node_limit=" << node_limit << '\n'
              << "time_limit_ms=" << time_limit_ms << '\n'
              << "bounded_noncheck_plies=" << bounded_noncheck_plies << '\n'
              << "full_qs_move_changes_vs_off=" << full_move_changes << '\n'
              << "full_qs_score_changes_vs_off=" << full_score_changes << '\n'
              << "bounded_move_changes_vs_full=" << bounded_vs_full_move_changes << '\n'
              << "bounded_score_changes_vs_full=" << bounded_vs_full_score_changes << '\n'
              << "full_qs_nodes_total=" << total_full_nodes << '\n'
              << "bounded_qs_nodes_total=" << total_bounded_nodes << '\n'
              << "full_qs_nodes_in_qs=" << total_full_qs_nodes << '\n'
              << "bounded_qs_nodes_in_qs=" << total_bounded_qs_nodes << '\n'
              << "bounded_qs_cap_hits_total=" << total_bounded_cap_hits << '\n'
              << "jsonl_path=" << (jsonl_path.empty() ? "disabled" : jsonl_path) << '\n';
    print_environment();
}

bool parse_tactical_options(int argc, char** argv, int first,
                            int& depth, std::uint64_t& node_limit,
                            std::uint64_t& time_limit_ms,
                            int& bounded_noncheck_plies,
                            std::string& evaluator_name,
                            std::string& jsonl_path) {
    for (int index = first; index < argc;) {
        const std::string_view option(argv[index]);
        if (index + 1 >= argc) {
            std::cerr << "Missing value for tactical-suite option.\n";
            return false;
        }
        if (option == "--evaluator") {
            evaluator_name = argv[index + 1];
            if (evaluator_name != "material" && evaluator_name != "material-pawn") {
                std::cerr << "Evaluator must be 'material' or 'material-pawn'.\n";
                return false;
            }
            index += 2;
            continue;
        }
        if (option == "--jsonl") {
            jsonl_path = argv[index + 1];
            if (jsonl_path.empty()) {
                std::cerr << "JSONL path must not be empty.\n";
                return false;
            }
            index += 2;
            continue;
        }
        std::uint64_t value = 0;
        if (!parse_positive_u64(argv[index + 1], value)) {
            std::cerr << "Tactical-suite values must be positive integers.\n";
            return false;
        }
        if (option == "--depth" && value < static_cast<std::uint64_t>(muse::max_search_ply)) {
            depth = static_cast<int>(value);
        } else if (option == "--nodes" && value <= 10'000'000) {
            node_limit = value;
        } else if (option == "--time-ms" && value <= 3'600'000) {
            time_limit_ms = value;
        } else if (option == "--bounded-plies" && value <= 16) {
            bounded_noncheck_plies = static_cast<int>(value);
        } else {
            std::cerr << "Unknown or out-of-range tactical-suite option: " << option << '\n';
            return false;
        }
        index += 2;
    }
    return true;
}

void print_usage(const char* executable) {
    std::cout << "MUSE CHESS ENGINE\n"
              << "Usage:\n"
              << "  " << executable << " --generate-f6-corpus <output-prefix>\n"
              << "  " << executable << " --perft <depth>\n"
              << "  " << executable << " --search <depth> [--evaluator material|material-pawn] [--no-quiescence-search|--full-quiescence-search]\n"
              << "  " << executable << " --match <pairs> [--nodes-per-move <nodes>] [--max-plies <plies>] [--no-quiescence-search|--full-quiescence-search]\n"
              << "  " << executable << " --match-suite [--nodes-per-move <nodes>] [--max-plies <plies>] [--audit-jsonl <path>] [--candidate-audit-jsonl <path>] [--root-candidate-audit-jsonl <path>] [--history-aware-search] [--quiescence-search|--no-quiescence-search|--full-quiescence-search]\n"
              << "  " << executable << " --tactical-suite [--depth <depth>] [--nodes <nodes>] [--time-ms <ms>] [--evaluator material|material-pawn] [--jsonl <path>]\n"
              << "  " << executable << " --long-exchange-suite [--depth <depth>] [--nodes <nodes>] [--time-ms <ms>] [--bounded-plies <plies>] [--evaluator material|material-pawn] [--jsonl <path>]\n"
              << "  " << executable << " --heldout-exchange-suite [--depth <depth>] [--nodes <nodes>] [--time-ms <ms>] [--bounded-plies <plies>] [--evaluator material|material-pawn] [--jsonl <path>]\n"
              << "  " << executable << " --generate-position-corpus <output.tsv>\n"
              << "  " << executable << " --generate-f5-position-corpus <output.tsv>\n"
              << "  " << executable << " --position-corpus-suite <corpus.tsv> [--split all|primary|heldout] [--depth <depth>] [--nodes <nodes>] [--bounded-plies <plies>] [--evaluator material|material-pawn] [--jsonl <path>]\n"
              << "  " << executable << " --qs-match-suite <corpus.tsv> [--split primary|heldout] --evaluator material|material-pawn --nodes-per-move <nodes> --max-plies <plies> --audit-jsonl <path>\n"
              << "  " << executable << " --qs-match-f5-suite <corpus.tsv> [--split primary|heldout] --evaluator material|material-pawn --nodes-per-move <nodes> --max-plies <plies> --audit-jsonl <path>\n"
              << "  " << executable << " --qs-match-f6-suite <corpus.tsv> [--split primary|heldout] --evaluator material|material-pawn --nodes-per-move <nodes> --max-plies <plies> --audit-jsonl <path> (depth=16)\n";
}

bool parse_depth(const char* text, int& depth, int maximum) {
    const std::string_view value(text);
    const auto parsed = std::from_chars(value.data(), value.data() + value.size(), depth);
    return parsed.ec == std::errc{} && parsed.ptr == value.data() + value.size() &&
           depth >= 1 && depth <= maximum;
}

bool parse_positive_u64(const char* text, std::uint64_t& value) {
    const std::string_view input(text);
    const auto parsed = std::from_chars(input.data(), input.data() + input.size(), value);
    return parsed.ec == std::errc{} && parsed.ptr == input.data() + input.size() &&
           value > 0;
}

bool parse_qs_match_options(int argc, char** argv, int first,
                             muse::MatchConfig& config,
                             std::string& split_filter) {
    bool evaluator_seen = false;
    bool audit_seen = false;
    for (int index = first; index < argc;) {
        const std::string_view option(argv[index]);
        if (index + 1 >= argc) {
            std::cerr << "Missing value for paired-QS match option.\n";
            return false;
        }
        const std::string_view value(argv[index + 1]);
        if (option == "--split") {
            if (value != "primary" && value != "heldout") {
                std::cerr << "Split must be primary or heldout.\n";
                return false;
            }
            split_filter = value;
        } else if (option == "--evaluator") {
            if (value != "material" && value != "material-pawn") {
                std::cerr << "Evaluator must be material or material-pawn.\n";
                return false;
            }
            config.comparison_evaluator = value;
            evaluator_seen = true;
        } else if (option == "--audit-jsonl") {
            config.audit_jsonl_path = value;
            audit_seen = true;
        } else {
            std::uint64_t parsed = 0;
            if (!parse_positive_u64(argv[index + 1], parsed)) {
                std::cerr << "Match option values must be positive integers.\n";
                return false;
            }
            if (option == "--nodes-per-move" && parsed <= 10'000'000) {
                config.node_limit_per_move = parsed;
            } else if (option == "--max-plies" && parsed <= 1000) {
                config.max_plies = static_cast<std::size_t>(parsed);
            } else {
                std::cerr << "Unknown or out-of-range paired-QS option: " << option << '\n';
                return false;
            }
        }
        index += 2;
    }
    if (!evaluator_seen || !audit_seen || config.audit_jsonl_path.empty()) {
        std::cerr << "Paired-QS match requires --evaluator and --audit-jsonl.\n";
        return false;
    }
    return true;
}

bool parse_match_options(int argc, char** argv, int first,
                         muse::MatchConfig& config, bool allow_audit = false) {
    for (int index = first; index < argc;) {
        const std::string_view option(argv[index]);
        if (option == "--history-aware-search" && allow_audit) {
            config.history_aware_search = true;
            ++index;
            continue;
        }
        if (option == "--quiescence-search") {
            config.quiescence_search = true;
            config.quiescence_max_noncheck_plies = 4;
            ++index;
            continue;
        }
        if (option == "--no-quiescence-search") {
            config.quiescence_search = false;
            ++index;
            continue;
        }
        if (option == "--full-quiescence-search") {
            config.quiescence_search = true;
            config.quiescence_max_noncheck_plies = 0;
            ++index;
            continue;
        }
        if (index + 1 >= argc) {
            std::cerr << "Missing value for match option.\n";
            return false;
        }
        if (option == "--audit-jsonl" && allow_audit) {
            config.audit_jsonl_path = argv[index + 1];
            if (config.audit_jsonl_path.empty()) {
                std::cerr << "Audit JSONL path must not be empty.\n";
                return false;
            }
            index += 2;
            continue;
        }
        if (option == "--candidate-audit-jsonl" && allow_audit) {
            config.candidate_audit_jsonl_path = argv[index + 1];
            if (config.candidate_audit_jsonl_path.empty()) {
                std::cerr << "Candidate audit JSONL path must not be empty.\n";
                return false;
            }
            index += 2;
            continue;
        }
        if (option == "--root-candidate-audit-jsonl" && allow_audit) {
            config.root_candidate_audit_jsonl_path = argv[index + 1];
            if (config.root_candidate_audit_jsonl_path.empty()) {
                std::cerr << "Root candidate audit JSONL path must not be empty.\n";
                return false;
            }
            index += 2;
            continue;
        }
        std::uint64_t value = 0;
        if (!parse_positive_u64(argv[index + 1], value)) {
            std::cerr << "Match option values must be positive integers.\n";
            return false;
        }
        if (option == "--nodes-per-move" && value <= 10'000'000) {
            config.node_limit_per_move = value;
        } else if (option == "--max-plies" && value <= 1000) {
            config.max_plies = static_cast<std::size_t>(value);
        } else {
            std::cerr << "Unknown or out-of-range match option: " << option << '\n';
            return false;
        }
        index += 2;
    }
    return true;
}

void print_match_stats(const char* prefix, const muse::EvaluatorMatchStats& stats) {
    const double seconds = std::chrono::duration<double>(stats.elapsed).count();
    const double nps = seconds > 0.0 ? static_cast<double>(stats.nodes) / seconds : 0.0;
    const double mean_depth = stats.searches > 0
        ? static_cast<double>(stats.completed_depth_total) /
              static_cast<double>(stats.searches)
        : 0.0;
    std::cout << prefix << "_nodes=" << stats.nodes << '\n'
              << prefix << "_quiescence_nodes=" << stats.quiescence_nodes << '\n'
              << prefix << "_quiescence_cap_hits=" << stats.quiescence_cap_hits << '\n'
              << prefix << "_elapsed_ns=" << stats.elapsed.count() << '\n'
              << prefix << "_nps=" << nps << '\n'
              << prefix << "_searches=" << stats.searches << '\n'
              << prefix << "_mean_completed_depth=" << mean_depth << '\n';
}

int run_match(const muse::MatchConfig& config,
              const muse::MatchSummary& summary,
              const char* benchmark,
              std::size_t positions,
              double games_per_minute = -1.0) {
    std::cout << "benchmark=" << benchmark << '\n'
              << "pairs=" << config.pairs << '\n'
              << "positions=" << positions << '\n'
              << "games=" << summary.games.size() << '\n'
              << "nodes_per_move=" << config.node_limit_per_move << '\n'
              << "max_plies=" << config.max_plies << '\n'
              << "search_depth_limit=" << config.search_depth_limit << '\n'
              << "history_aware_search=" << (config.history_aware_search ? "true" : "false") << '\n'
              << "quiescence_search=" << (config.quiescence_search || config.paired_qs_comparison ? "true" : "false") << '\n'
              << "quiescence_max_noncheck_plies=" << (config.paired_qs_comparison ? config.bounded_qs_cap : config.quiescence_max_noncheck_plies) << '\n'
              << "paired_qs_comparison=" << (config.paired_qs_comparison ? "true" : "false") << '\n'
              << "bounded_qs_cap=" << (config.paired_qs_comparison ? config.bounded_qs_cap : 0) << '\n'
              << "candidate_audit_enabled=" << (!config.candidate_audit_jsonl_path.empty() ? "true" : "false") << '\n'
              << "evaluator_a=" << (config.paired_qs_comparison ? config.comparison_evaluator : "material") << '\n'
              << "evaluator_b=" << (config.paired_qs_comparison ? config.comparison_evaluator : "material-pawn") << '\n'
              << "search_mode_a=" << (config.paired_qs_comparison ? "full_qs" :
                  (!config.quiescence_search ? "qs_off" :
                   (config.quiescence_max_noncheck_plies == 0 ? "full_qs" : "bounded_qs"))) << '\n'
              << "search_mode_b=" << (config.paired_qs_comparison ? "bounded_qs" :
                  (!config.quiescence_search ? "qs_off" :
                   (config.quiescence_max_noncheck_plies == 0 ? "full_qs" : "bounded_qs"))) << '\n';
    if (!config.audit_jsonl_path.empty()) {
        std::cout << "audit_jsonl_path=" << config.audit_jsonl_path << '\n';
    }
    if (!config.candidate_audit_jsonl_path.empty()) {
        std::cout << "candidate_audit_jsonl_path=" << config.candidate_audit_jsonl_path << '\n';
    }
    if (!config.audit_jsonl_path.empty() || !config.candidate_audit_jsonl_path.empty()) {
        std::cout << "games_per_minute_including_diagnostics=" << games_per_minute << '\n';
    }
    for (std::size_t index = 0; index < summary.games.size(); ++index) {
        const auto& game = summary.games[index];
        const std::string prefix = "game_" + std::to_string(index + 1) + "_";
        std::cout << prefix << "pair=" << game.pair_number << '\n'
                  << prefix << "position_id=" << game.position_id << '\n'
                  << prefix << "category=" << game.category << '\n'
                  << prefix << "fen=" << game.fen << '\n'
                  << prefix << "a_color="
                  << (game.a_color == muse::Color::white ? "white" : "black") << '\n'
                  << prefix << "outcome=" << muse::to_string(game.outcome) << '\n'
                  << prefix << "end_reason=" << muse::to_string(game.adjudication.reason) << '\n'
                  << prefix << "plies=" << game.plies << '\n';
        print_match_stats((prefix + "a").c_str(), game.evaluator_stats[0]);
        print_match_stats((prefix + "b").c_str(), game.evaluator_stats[1]);
    }
    std::cout << "a_wins=" << summary.a_wins << '\n'
              << "b_wins=" << summary.b_wins << '\n'
              << "draws=" << summary.draws << '\n'
              << "truncated=" << summary.truncated << '\n';
    print_environment();
    return 0;
}
}

int main(int argc, char** argv) {
    if (argc == 1) {
        print_usage(argv[0]);
        return 0;
    }

    const std::string_view command(argv[1]);
    if (command == "--generate-f6-corpus") {
        if (argc != 3 || std::string_view(argv[2]).empty()) {
            print_usage(argv[0]);
            return 2;
        }
        try {
            const auto corpus = muse::generate_f6_position_corpus();
            std::string error;
            if (!muse::validate_f6_position_corpus(corpus, {}, &error))
                throw std::runtime_error("F6 validation failed: " + error);
            const std::string prefix(argv[2]);
            muse::write_f6_position_tsv(corpus, prefix + ".positions.tsv");
            muse::write_f6_game_inventory_tsv(corpus, prefix + ".games.tsv");
            std::cout << "corpus=F6\nmaster_seed=" << corpus.master_seed
                      << "\npositions=" << corpus.entries.size()
                      << "\nprimary_games=" << corpus.primary_games.size()
                      << "\nheldout_games=" << corpus.heldout_games.size()
                      << "\npositions_tsv=" << prefix << ".positions.tsv"
                      << "\ngames_tsv=" << prefix << ".games.tsv\n";
            print_environment();
            return 0;
        } catch (const std::exception& error) {
            std::cerr << "F6 export failed: " << error.what() << '\n';
            return 1;
        }
    }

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
        if (argc < 3 || argc > 7) {
            print_usage(argv[0]);
            return 2;
        }
        int depth = 0;
        if (!parse_depth(argv[2], depth, muse::max_search_ply - 1)) {
            std::cerr << "Search depth must be an integer from 1 to 127.\n";
            return 2;
        }
        std::string_view evaluator_name = "material";
        bool quiescence_enabled = true;
        int quiescence_cap = 4;
        for (int index = 3; index < argc;) {
            const std::string_view option(argv[index]);
            if (option == "--no-quiescence-search") {
                quiescence_enabled = false;
                ++index;
            } else if (option == "--quiescence-search") {
                quiescence_enabled = true;
                quiescence_cap = 4;
                ++index;
            } else if (option == "--full-quiescence-search") {
                quiescence_enabled = true;
                quiescence_cap = 0;
                ++index;
            } else if (option == "--evaluator" && index + 1 < argc) {
                evaluator_name = argv[index + 1];
                if (evaluator_name != "material" && evaluator_name != "material-pawn") {
                    std::cerr << "Evaluator must be 'material' or 'material-pawn'.\n";
                    return 2;
                }
                index += 2;
            } else {
                print_usage(argv[0]);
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
        const auto result = muse::search(position, evaluator,
            {.max_depth = depth, .quiescence_search = quiescence_enabled,
             .quiescence_max_noncheck_plies = quiescence_cap});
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
                  << "quiescence_search=" << (quiescence_enabled ? "true" : "false") << '\n'
                  << "quiescence_max_noncheck_plies=" << (quiescence_enabled ? quiescence_cap : 0) << '\n'
                  << "quiescence_nodes=" << result.quiescence_nodes << '\n'
                  << "root_score=" << result.score << '\n'
                  << "best_move=" << (result.best_move ? move_name(*result.best_move) : "none") << '\n';
        print_environment();
        return 0;
    }



    if (command == "--generate-position-corpus") {
        if (argc != 3) {
            print_usage(argv[0]);
            return 2;
        }
        try {
            write_f4_corpus(argv[2]);
            print_environment();
            return 0;
        } catch (const std::exception& error) {
            std::cerr << "F4 corpus generation failed: " << error.what() << '\n';
            return 1;
        }
    }


    if (command == "--generate-f5-position-corpus") {
        if(argc!=3){print_usage(argv[0]);return 2;}
        try{write_f5_corpus(argv[2]);print_environment();return 0;}
        catch(const std::exception& e){std::cerr<<"F5 corpus generation failed: "<<e.what()<<'\n';return 1;}
    }

    if (command == "--qs-match-f6-suite") {
        if (argc < 3) { print_usage(argv[0]); return 2; }
        std::string split = "primary";
        muse::MatchConfig config;
        config.paired_qs_comparison = true;
        config.search_depth_limit = 16;
        if (!parse_qs_match_options(argc, argv, 3, config, split)) return 2;
        try {
            const auto fixtures = load_f6_corpus(argv[2]);
            std::vector<muse::MatchPosition> positions;
            for (const auto& f : fixtures) {
                if (f.split == split)
                    positions.push_back({f.id, f.category, f.fen, f.split,
                                         f.seed, f.game_index, f.ply});
            }
            const std::size_t expected = split == "primary" ? 256 : 128;
            if (positions.size() != expected)
                throw std::runtime_error("F6 selected split has an unexpected root count");
            config.pairs = positions.size();
            const auto start = std::chrono::steady_clock::now();
            const auto summary = muse::run_paired_match(config, positions);
            const double minutes = std::chrono::duration<double>(
                std::chrono::steady_clock::now() - start).count() / 60.0;
            const double gpm = minutes > 0.0
                ? static_cast<double>(summary.games.size()) / minutes : 0.0;
            append_audit_metadata(config, gpm);
            std::cout << "qs_match_corpus=F6_game_disjoint\n"
                      << "qs_match_split=" << split << '\n'
                      << "qs_match_protocol=player_a_full_qs_vs_player_b_bounded_cap4\n"
                      << "qs_match_expected_games=" << expected * 2 << '\n';
            return run_match(config, summary, "paired_qs_match_f6_suite",
                             positions.size(), gpm);
        } catch (const std::exception& error) {
            std::cerr << "F6 paired QS match failed: " << error.what() << '\n';
            return 1;
        }
    }

    if (command == "--qs-match-f5-suite") {
        if(argc<3){print_usage(argv[0]);return 2;}
        std::string split="primary";muse::MatchConfig config;config.paired_qs_comparison=true;
        if(!parse_qs_match_options(argc,argv,3,config,split))return 2;
        try{
            const auto fixtures=load_f5_corpus(argv[2]);std::vector<muse::MatchPosition> positions;
            for(const auto& f:fixtures)if(f.split==split)positions.push_back({f.id,f.category,f.fen});
            if(positions.empty())throw std::runtime_error("Selected F5 split is empty");
            config.pairs=positions.size();const auto start=std::chrono::steady_clock::now();
            const auto summary=muse::run_paired_match(config,positions);
            const double minutes=std::chrono::duration<double>(std::chrono::steady_clock::now()-start).count()/60.0;
            const double gpm=minutes>0.0?static_cast<double>(summary.games.size())/minutes:0.0;
            append_audit_metadata(config,gpm);
            std::cout<<"qs_match_corpus=F5_independent\n"<<"qs_match_split="<<split<<'\n'
                     <<"qs_match_protocol=player_a_full_qs_vs_player_b_bounded_cap4\n";
            return run_match(config,summary,"paired_qs_match_f5_suite",positions.size(),gpm);
        }catch(const std::exception&e){std::cerr<<"F5 paired QS match failed: "<<e.what()<<'\n';return 1;}
    }

    if (command == "--position-corpus-suite") {
        if (argc < 3) {
            print_usage(argv[0]);
            return 2;
        }
        int depth = 4;
        std::uint64_t node_limit = 50'000;
        std::uint64_t time_limit_ms = 0;
        int bounded_noncheck_plies = 4;
        std::string evaluator_name = "material";
        std::string jsonl_path;
        std::string split_filter = "all";
        int options_first = 3;
        if (argc > 3 && std::string_view(argv[3]) == "--split") {
            if (argc < 5) {
                std::cerr << "--split requires all, primary, or heldout.\n";
                return 2;
            }
            split_filter = argv[4];
            if (split_filter != "all" && split_filter != "primary" &&
                split_filter != "heldout") {
                std::cerr << "Unknown F4 split: " << split_filter << '\n';
                return 2;
            }
            options_first = 5;
        }
        if (!parse_tactical_options(argc, argv, options_first, depth, node_limit,
                                    time_limit_ms, bounded_noncheck_plies,
                                    evaluator_name, jsonl_path)) return 2;
        try {
            auto fixtures = load_f4_corpus(argv[2]);
            if (split_filter != "all") {
                std::vector<OwnedPositionFixture> selected;
                for (auto& fixture : fixtures) {
                    if (fixture.split == split_filter)
                        selected.push_back(std::move(fixture));
                }
                fixtures = std::move(selected);
            }
            if (fixtures.empty()) throw std::runtime_error("Selected F4 split is empty");
            run_tactical_suite(fixtures, "f4_real_position_" + split_filter, depth, node_limit,
                               time_limit_ms, bounded_noncheck_plies,
                               evaluator_name, jsonl_path);
            return 0;
        } catch (const std::exception& error) {
            std::cerr << "F4 position suite failed: " << error.what() << '\n';
            return 1;
        }
    }

    if (command == "--qs-match-suite") {
        if (argc < 3) {
            print_usage(argv[0]);
            return 2;
        }
        std::string split_filter = "primary";
        muse::MatchConfig config;
        config.paired_qs_comparison = true;
        if (!parse_qs_match_options(argc, argv, 3, config, split_filter)) return 2;
        try {
            auto fixtures = load_f4_corpus(argv[2]);
            std::vector<muse::MatchPosition> positions;
            for (const auto& fixture : fixtures) {
                if (fixture.split == split_filter) {
                    positions.push_back({fixture.id, fixture.category, fixture.fen});
                }
            }
            if (positions.empty()) throw std::runtime_error("Selected F4 split is empty");
            config.pairs = positions.size();
            const auto match_start = std::chrono::steady_clock::now();
            const auto summary = muse::run_paired_match(config, positions);
            const double elapsed_minutes =
                std::chrono::duration<double>(std::chrono::steady_clock::now() - match_start).count() / 60.0;
            const double games_per_minute = elapsed_minutes > 0.0
                ? static_cast<double>(summary.games.size()) / elapsed_minutes : 0.0;
            append_audit_metadata(config, games_per_minute);
            std::cout << "qs_match_split=" << split_filter << '\n'
                      << "qs_match_protocol=player_a_full_qs_vs_player_b_bounded_cap4\n";
            return run_match(config, summary, "paired_qs_match_suite", positions.size(),
                             games_per_minute);
        } catch (const std::exception& error) {
            std::cerr << "Paired QS match suite failed: " << error.what() << '\n';
            return 1;
        }
    }

    if (command == "--tactical-suite") {
        int depth = 4;
        std::uint64_t node_limit = 50'000;
        std::uint64_t time_limit_ms = 0;
        int bounded_noncheck_plies = 2;
        std::string evaluator_name = "material";
        std::string jsonl_path;
        if (!parse_tactical_options(argc, argv, 2, depth, node_limit,
                                    time_limit_ms, bounded_noncheck_plies, evaluator_name, jsonl_path)) return 2;
        try {
            run_tactical_suite(muse::tactical_fixtures, "tactical", depth, node_limit, time_limit_ms,
                               bounded_noncheck_plies, evaluator_name, jsonl_path);
            return 0;
        } catch (const std::exception& error) {
            std::cerr << "Tactical suite failed: " << error.what() << '\n';
            return 1;
        }
    }


    if (command == "--long-exchange-suite") {
        int depth = 4;
        std::uint64_t node_limit = 50'000;
        std::uint64_t time_limit_ms = 0;
        int bounded_noncheck_plies = 2;
        std::string evaluator_name = "material";
        std::string jsonl_path;
        if (!parse_tactical_options(argc, argv, 2, depth, node_limit,
                                    time_limit_ms, bounded_noncheck_plies, evaluator_name, jsonl_path)) return 2;
        try {
            run_tactical_suite(muse::long_exchange_fixtures, "long_exchange", depth,
                               node_limit, time_limit_ms, bounded_noncheck_plies,
                               evaluator_name, jsonl_path);
            return 0;
        } catch (const std::exception& error) {
            std::cerr << "Long-exchange suite failed: " << error.what() << '\n';
            return 1;
        }
    }


    if (command == "--heldout-exchange-suite") {
        int depth = 4;
        std::uint64_t node_limit = 50'000;
        std::uint64_t time_limit_ms = 0;
        int bounded_noncheck_plies = 4;
        std::string evaluator_name = "material";
        std::string jsonl_path;
        if (!parse_tactical_options(argc, argv, 2, depth, node_limit,
                                    time_limit_ms, bounded_noncheck_plies, evaluator_name, jsonl_path)) return 2;
        try {
            run_tactical_suite(muse::heldout_exchange_fixtures, "heldout_exchange", depth,
                               node_limit, time_limit_ms, bounded_noncheck_plies,
                               evaluator_name, jsonl_path);
            return 0;
        } catch (const std::exception& error) {
            std::cerr << "Held-out exchange suite failed: " << error.what() << '\n';
            return 1;
        }
    }

    if (command == "--match") {
        if (argc < 3 || argc > 10) {
            print_usage(argv[0]);
            return 2;
        }
        std::uint64_t pairs = 0;
        if (!parse_positive_u64(argv[2], pairs) || pairs > 100) {
            std::cerr << "Match pairs must be an integer from 1 to 100.\n";
            return 2;
        }
        muse::MatchConfig config;
        config.pairs = static_cast<std::size_t>(pairs);
        if (!parse_match_options(argc, argv, 3, config)) return 2;
        try {
            const auto summary = muse::run_paired_match(config);
            return run_match(config, summary, "paired_match", config.pairs);
        } catch (const std::exception& error) {
            std::cerr << "Match failed: " << error.what() << '\n';
            return 1;
        }
    }

    if (command == "--match-suite") {
        muse::MatchConfig config;
        const auto positions = muse::default_match_suite();
        config.pairs = positions.size();
        if (!parse_match_options(argc, argv, 2, config, true)) return 2;
        try {
            const auto match_start = std::chrono::steady_clock::now();
            const auto summary = muse::run_paired_match(config, positions);
            const double elapsed_minutes =
                std::chrono::duration<double>(std::chrono::steady_clock::now() - match_start).count() / 60.0;
            const double games_per_minute = elapsed_minutes > 0.0
                ? static_cast<double>(summary.games.size()) / elapsed_minutes : 0.0;
            append_audit_metadata(config, games_per_minute);
            std::cout << "suite_version=2\n";
            return run_match(config, summary, "diverse_match_suite", positions.size(),
                             games_per_minute);
        } catch (const std::exception& error) {
            std::cerr << "Match suite failed: " << error.what() << '\n';
            return 1;
        }
    }

    print_usage(argv[0]);
    return 2;
}
