# MUSE CHESS ENGINE

A CPU-native self-improving chess engine built from scratch.

## Project direction

- C++20 search engine core, designed for CPU execution.
- Bitboard board representation and correctness-first legal move generation.
- Negamax / Alpha-Beta / PVS search planned after the move-generation foundation.
- Handcrafted evaluation first; a compact self-trained neural evaluator may be explored later.
- Self-play and controlled engine-vs-engine testing for improvement.
- No Stockfish or other external chess engines, no external teacher labels, and no imported engine weights.

## Development status

See [ROADMAP.md](ROADMAP.md) and the canonical [Phase 0 issue](https://github.com/akarasaman/muse-chess-engine/issues/1).

This repository is independent of `muse-chess-omega`. Historical research may inform hypotheses, but old engine code and the old MCTS/Policy/Value architecture are not carried forward.

## Build

Build instructions will be added with the Phase 0 CMake scaffold.

## License

MIT License. See [LICENSE](LICENSE).


## Experimental search options

Quiescence Search is opt-in and disabled by default. The diverse paired suite can be run with
`--match-suite --quiescence-search`. The option keeps the configured per-move node cap shared
between ordinary search and quiescence nodes. Match summaries and audit ply records report
`quiescence_nodes` separately; nominal completed depth is not increased by the extension.

The initial quiescence implementation searches captures (including en passant), all promotions,
and every legal evasion when the side to move is in check. It does not add quiet checks, SEE,
delta pruning, or a separate node budget. Its playing-strength effect must be established by
controlled comparison before considering a default change.
