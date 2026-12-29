# Phase 2F-J: F6 game-disjoint corpus protocol

## Frozen generation protocol

- Corpus version: F6
- Master seed: 20261230
- Source-game inventory: exactly 512 game identifiers
- Game identifier: `(seed, game_index)`, where the per-game seed is derived deterministically from the master seed and game index
- Split: sort the complete source-game inventory by the registered 64-bit mixing rank, tie-break by game_index, then assign ranks 0-255 to Primary and 256-511 to Held-out
- **The source-game split is completed before any legal playout or position candidate extraction.**
- Playout limit: 180 plies; generation API permits 80-400 but the registered experiment uses 180
- Position target: 384 unique nonterminal roots

## Frozen quotas

| Partition | in_check | capture_rich | quiet | Total |
|---|---:|---:|---:|---:|
| Primary | 32 | 96 | 128 | 256 |
| Held-out | 16 | 48 | 64 | 128 |

Each category is divided equally by side to move:

| Partition | Category | White | Black |
|---|---|---:|---:|
| Primary | in_check | 16 | 16 |
| Primary | capture_rich | 48 | 48 |
| Primary | quiet | 64 | 64 |
| Held-out | in_check | 8 | 8 |
| Held-out | capture_rich | 24 | 24 |
| Held-out | quiet | 32 | 32 |

## Category definitions

- `in_check`: side to move is in check. This category takes precedence over the other two.
- `capture_rich`: not in check, and the current position has at least two legal capture moves. En-passant captures count.
- `quiet`: not in check, and the current position has fewer than two legal capture moves.
- This is a property of the current position's legal move set, **not** a label derived from the preceding move. It is intentionally aligned with F5's category definition, not F4's `capture_after`.

## Identity and validation

- Position identity matches the frozen F5 convention: first four FEN fields (piece placement, side to move, castling rights, en-passant square). Halfmove/fullmove counters are excluded for compatibility with F5.
- Primary and Held-out source-game identifier sets must be disjoint.
- Every selected position's provenance must belong to the game inventory for its declared partition.
- F6 positions must be unique under the above identity.
- If frozen F5 entries are supplied to the validator, F6/F5 identity overlap is rejected.
- Any quota shortfall is a hard generation failure. Do not change quotas, split membership, or seeds after inspecting engine-vs-engine outcomes.

## Reproducibility and pending freeze

Generate twice and compare ordered entries/serialized TSV byte-for-byte. Record the exact source-game inventory, split assignment, corpus rows, row counts, generator revision, and SHA-256 values in the eventual frozen manifest.

The F5 frozen TSV must be supplied to run the real F6-vs-F5 overlap audit. The generator's validator accepts those frozen entries explicitly; the F5 artifact itself must remain unchanged.
