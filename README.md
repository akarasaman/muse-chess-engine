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

Quiescence Search is enabled by default with a four-ply cap on consecutive non-check tactical
expansions. This bounded policy was adopted after independent F4/F5 paired-match audits; it
improves completed depth under a fixed node budget in those corpora, but is not proof of universal
playing-strength gain or tactical equivalence to Full QS. For `--search`, `--match`, and `--match-suite`, use `--no-quiescence-search` to disable QS, or
`--full-quiescence-search` for uncapped Full QS. The legacy `--quiescence-search` flag remains
accepted and selects the default cap4 policy. The same modes are available through the `SearchLimits`
API. The configured per-move node cap is shared
between ordinary search and quiescence nodes. Match summaries and audit ply records report
`quiescence_nodes` separately; nominal completed depth is not increased by the extension.

The initial quiescence implementation searches captures (including en passant), all promotions,
and every legal evasion when the side to move is in check. It does not add quiet checks, SEE,
delta pruning, or a separate node budget. Full QS and QS-off remain available as explicit audit controls. The tactical comparison harness
keeps its QS-off baseline explicit so a change to the normal default cannot contaminate comparisons.
