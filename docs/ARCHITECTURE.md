# Architecture

## Design goal

Build a strong chess engine around efficient CPU search and an independently developed evaluation function. Correctness precedes optimization.

## Planned layers

1. **Position core** — bitboards, side to move, castling rights, en-passant square, clocks, Zobrist key.
2. **Rules core** — attacks, pseudo-legal moves, legal filtering, make/unmake, FEN, perft.
3. **Search** — iterative deepening, Negamax Alpha-Beta, PVS, transposition table, move ordering, quiescence, then measured selective-search techniques.
4. **Evaluation** — handcrafted evaluation first; compact incrementally updated neural evaluation is a later research option, not an assumption.
5. **Protocol** — UCI after core correctness and basic search.
6. **Improvement loop** — self-play, position analysis, candidate-vs-champion arena, reproducible promotion gates.

## Phase boundaries

Phase 0 is board/rules correctness and perft. Search and evaluation are deliberately excluded until Phase 0 passes. Neural evaluation and self-play training are later, independently evaluated options.

## Non-dependencies

No external chess engine, external engine weights, opening book, human PGN training set, or external best-move labels. The core has no third-party runtime dependency.
