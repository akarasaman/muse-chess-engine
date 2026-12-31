cmake_minimum_required(VERSION 3.20)
project(muse_chess_engine VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

option(MUSE_ENABLE_WARNINGS "Enable strict compiler warnings" ON)

add_library(muse_engine
    src/position.cpp
    src/rules.cpp
    src/attacks.cpp
    src/evaluation.cpp
    src/pawn_structure.cpp
    src/game.cpp
    src/match.cpp
    src/search.cpp
    src/f6_position_corpus.cpp
    src/f6_position_corpus_io.cpp
    src/position_corpus.cpp
    src/f5_position_corpus.cpp
)
target_include_directories(muse_engine PUBLIC include)

if(MUSE_ENABLE_WARNINGS)
    if(MSVC)
        target_compile_options(muse_engine PRIVATE /W4 /permissive-)
    else()
        target_compile_options(muse_engine PRIVATE -Wall -Wextra -Wpedantic -Wconversion -Wshadow)
    endif()
endif()

add_executable(muse-engine src/main.cpp)
target_link_libraries(muse-engine PRIVATE muse_engine)
execute_process(
    COMMAND git rev-parse --short HEAD
    WORKING_DIRECTORY ${CMAKE_SOURCE_DIR}
    OUTPUT_VARIABLE MUSE_GIT_COMMIT
    OUTPUT_STRIP_TRAILING_WHITESPACE
    ERROR_QUIET
)
if(NOT MUSE_GIT_COMMIT)
    set(MUSE_GIT_COMMIT "unknown")
endif()
target_compile_definitions(muse-engine PRIVATE
    MUSE_BUILD_TYPE="$<CONFIG>"
    MUSE_GIT_COMMIT="${MUSE_GIT_COMMIT}"
)

enable_testing()
add_executable(muse-engine-tests tests/test_main.cpp)
target_link_libraries(muse-engine-tests PRIVATE muse_engine)
add_test(NAME muse-engine-tests COMMAND muse-engine-tests)

add_executable(muse-search-tests tests/test_search.cpp)
target_link_libraries(muse-search-tests PRIVATE muse_engine)
add_test(NAME muse-search-tests COMMAND muse-search-tests)

add_executable(muse-rules-tests tests/test_rules.cpp)
target_link_libraries(muse-rules-tests PRIVATE muse_engine)
add_test(NAME muse-rules-tests COMMAND muse-rules-tests)

add_executable(muse-attacks-tests tests/test_attacks.cpp)
target_link_libraries(muse-attacks-tests PRIVATE muse_engine)
add_test(NAME muse-attacks-tests COMMAND muse-attacks-tests)

add_executable(muse-evaluation-tests tests/test_evaluation.cpp)
target_link_libraries(muse-evaluation-tests PRIVATE muse_engine)
add_test(NAME muse-evaluation-tests COMMAND muse-evaluation-tests)

add_executable(muse-pawn-structure-tests tests/test_pawn_structure.cpp)
target_link_libraries(muse-pawn-structure-tests PRIVATE muse_engine)
add_test(NAME muse-pawn-structure-tests COMMAND muse-pawn-structure-tests)

add_executable(muse-game-tests tests/test_game.cpp)
target_link_libraries(muse-game-tests PRIVATE muse_engine)
add_test(NAME muse-game-tests COMMAND muse-game-tests)

add_executable(muse-match-tests tests/test_match.cpp)
target_link_libraries(muse-match-tests PRIVATE muse_engine)
add_test(NAME muse-match-tests COMMAND muse-match-tests)

add_executable(muse-f6-corpus-tests tests/test_f6_position_corpus.cpp)
target_link_libraries(muse-f6-corpus-tests PRIVATE muse_engine)
add_test(NAME muse-f6-corpus-tests COMMAND muse-f6-corpus-tests)

add_executable(muse-tactical-tests tests/test_tactical.cpp)
target_link_libraries(muse-tactical-tests PRIVATE muse_engine)
add_test(NAME muse-tactical-tests COMMAND muse-tactical-tests)

add_test(NAME muse-tactical-cli-smoke
    COMMAND muse-engine --tactical-suite --depth 1 --nodes 1000 --bounded-plies 1
            --jsonl ${CMAKE_CURRENT_BINARY_DIR}/tactical-suite-smoke.jsonl)

add_test(NAME muse-long-exchange-cli-smoke
    COMMAND muse-engine --long-exchange-suite --depth 1 --nodes 1000
            --bounded-plies 2
            --jsonl ${CMAKE_CURRENT_BINARY_DIR}/long-exchange-suite-smoke.jsonl)

add_test(NAME muse-heldout-exchange-cli-smoke
    COMMAND muse-engine --heldout-exchange-suite --depth 1 --nodes 1000
            --bounded-plies 4
            --jsonl ${CMAKE_CURRENT_BINARY_DIR}/heldout-exchange-suite-smoke.jsonl)

add_executable(muse-position-corpus-tests tests/test_position_corpus.cpp)
target_link_libraries(muse-position-corpus-tests PRIVATE muse_engine)
add_test(NAME muse-position-corpus-tests COMMAND muse-position-corpus-tests)

add_test(NAME muse-position-corpus-generator-cli-smoke
    COMMAND muse-engine --generate-position-corpus
            ${CMAKE_CURRENT_BINARY_DIR}/f4-position-corpus-smoke.tsv)

add_test(NAME muse-position-corpus-suite-cli-smoke
    COMMAND muse-engine --position-corpus-suite
            ${CMAKE_CURRENT_BINARY_DIR}/f4-position-corpus-smoke.tsv
            --split primary --depth 1 --nodes 1000 --bounded-plies 4
            --jsonl ${CMAKE_CURRENT_BINARY_DIR}/f4-position-suite-smoke.jsonl)
set_tests_properties(muse-position-corpus-suite-cli-smoke PROPERTIES
    DEPENDS muse-position-corpus-generator-cli-smoke)


add_test(NAME muse-qs-match-suite-cli-smoke
    COMMAND muse-engine --qs-match-suite
            ${CMAKE_CURRENT_BINARY_DIR}/f4-position-corpus-smoke.tsv
            --split heldout --evaluator material --nodes-per-move 1
            --max-plies 2
            --audit-jsonl ${CMAKE_CURRENT_BINARY_DIR}/qs-match-suite-smoke.jsonl)
set_tests_properties(muse-qs-match-suite-cli-smoke PROPERTIES
    DEPENDS muse-position-corpus-generator-cli-smoke)

add_executable(muse-f5-position-corpus-tests tests/test_f5_position_corpus.cpp)
target_link_libraries(muse-f5-position-corpus-tests PRIVATE muse_engine)
add_test(NAME muse-f5-position-corpus-tests COMMAND muse-f5-position-corpus-tests)
add_test(NAME muse-f5-position-corpus-generator-cli-smoke
    COMMAND muse-engine --generate-f5-position-corpus ${CMAKE_CURRENT_BINARY_DIR}/f5-position-corpus-smoke.tsv)
add_test(NAME muse-f5-qs-match-cli-smoke
    COMMAND muse-engine --qs-match-f5-suite ${CMAKE_CURRENT_BINARY_DIR}/f5-position-corpus-smoke.tsv
            --split heldout --evaluator material --nodes-per-move 1 --max-plies 2
            --audit-jsonl ${CMAKE_CURRENT_BINARY_DIR}/f5-qs-match-smoke.jsonl)
set_tests_properties(muse-f5-qs-match-cli-smoke PROPERTIES DEPENDS muse-f5-position-corpus-generator-cli-smoke)
