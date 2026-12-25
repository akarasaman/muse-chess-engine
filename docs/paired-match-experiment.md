# Paired evaluator match experiment

## Purpose

Compare the existing baseline evaluator A (`MaterialEvaluator`) with the
experimental evaluator B (`MaterialPawnEvaluator`) using complete games.
A position-level best-move difference is not treated as evidence of playing
strength.

## Fixed pilot protocol

- Start every game from the standard initial position.
- Run paired games: A plays White in the first game and Black in the second.
- Each side searches with its own evaluator.
- Give every move a fixed node budget; the default is 50,000 nodes.
- Stop a game after 200 plies by default.
- Adjudicate checkmate, stalemate, threefold repetition, the experimental
  50-move threshold, and the supported insufficient-material cases.
- Record a ply-limit result as truncation, not as a draw.
- The default pilot is 8 pairs (16 games).

The game adjudication policy is an experimental harness convention, not a
complete FIDE implementation. In particular, the current 50-move threshold
is auto-adjudicated and insufficient material is deliberately conservative.

## Reported measurements

Each game reports its pair number, evaluator A's color, outcome, end reason,
plies, and per-evaluator nodes, elapsed nanoseconds, search count, and
completed-depth sum. The CLI summary reports A wins, B wins, draws, and
truncations separately.

Averages and aggregate NPS are derived from the raw counters. Truncated games
must remain visible and must not be silently folded into the draw count.

## Interpretation

Eight pairs are a pilot, not a statistical conclusion. Repeat with more
positions and pairs before claiming an evaluator is stronger. Preserve the
exact commit, evaluator definitions, node budget, adjudication policy, and
runtime metadata with every experiment.
