# Evaluation Foundation

## Scope

This increment establishes the evaluation API, the White-positive component convention, the material baseline, and a bounded game-phase measure. It does not yet evaluate pawn structure, piece activity, or king safety, and it does not claim a playing-strength improvement.

## Score conventions

- Each component in `EvaluationBreakdown` is measured in centipawns from White's perspective.
- `total_white()` sums the component terms without considering the side to move.
- The `Evaluator::evaluate` interface continues to return a score from the side-to-move perspective. The sign is converted exactly once at the boundary.
- Terminal positions remain the responsibility of search, not static evaluation.
- Static evaluation must remain within `+/- max_static_evaluation_score`.

Unimplemented terms are present in the breakdown but remain zero. They will be implemented and tested independently.

## Material baseline

| Piece | Value |
|---|---:|
| Pawn | 100 |
| Knight | 320 |
| Bishop | 330 |
| Rook | 500 |
| Queen | 900 |
| King | 0 |

The material values preserve the Phase 1 baseline.

## Game phase

The initial phase measure uses remaining non-pawn material:

| Piece | Units |
|---|---:|
| Queen | 4 |
| Rook | 2 |
| Bishop | 1 |
| Knight | 1 |
| Pawn | 0 |
| King | 0 |

The total is clamped to [0, 24]. The initial position is 24; bare kings are 0. Clamping prevents promoted material from exceeding the initial phase maximum. This is a heuristic phase coordinate, not a claim about exact chess phases or move number.

The phase measure is currently exposed for later interpolation; it does not change material scores.

## Tests

Tests cover the material values and sign convention, White-positive breakdown stability across side-to-move changes, initial and bare-king phase values, individual piece phase contributions, promotion clamping, and explicit zero values for not-yet-implemented terms.
