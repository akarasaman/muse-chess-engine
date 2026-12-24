# MUSE CHESS ENGINE — ROADMAP

## Project principles

- Independent implementation; no code or architecture carry-over from MUSE CHESS OMEGA.
- CPU-first; retain the current execution environment.
- No Stockfish or other external chess engines, external teacher labels, opening-book labels, or imported engine weights.
- Correctness and reproducibility before playing strength claims.
- One material Phase per canonical Issue, dedicated branch, PR, human review, and explicit human merge.
- Preserve old experiment artifacts; never overwrite evidence.

## Phases

| Phase | Scope | Status | Canonical Issue |
|---|---|---|---|
| 0 | C++20 foundation, bitboards, legal move generation, make/unmake, FEN, perft | ACTIVE | #1 |
| 1 | Negamax, Alpha-Beta, iterative deepening, basic time control | PLANNED | TBD |
| 2 | PVS, transposition table, move ordering, quiescence | PLANNED | TBD |
| 3 | Handcrafted evaluation and parameter tuning | PLANNED | TBD |
| 4 | Self-play, arena testing, reproducible strength measurement | PLANNED | TBD |
| 5 | Compact independently trained neural evaluator research | PLANNED / CONDITIONAL | TBD |
| 6 | Search/evaluation integration and measured optimization | PLANNED | TBD |

## Current gate

Do not begin search implementation until Phase 0 acceptance criteria in Issue #1 pass. Do not begin self-play training before a stable legal move generator, search, and evaluation baseline exist.
