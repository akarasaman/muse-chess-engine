# Paired evaluator match experiment

## Existing initial-position pilot

The original `--match <pairs>` command remains unchanged in purpose:

- Start every game from the standard initial position.
- Run paired games: A plays White in the first game and Black in the second.
- Each side searches with its own evaluator.
- Give every move a fixed node budget; the default is 50,000 nodes.
- Stop a game after 200 plies by default.
- Adjudicate checkmate, stalemate, threefold repetition, the experimental
  50-move threshold, and the supported insufficient-material cases.
- Record a ply-limit result as truncation, not as a draw.

Repeating this command is useful as a deterministic control, but repeated
pairs from the same initial position are not independent starting-position
samples. In a deterministic engine they can reproduce the same trajectories.

## Diverse fixed-position suite

Run `--match-suite` to compare the same evaluators on the versioned default
suite:

- 16 distinct fixed FEN positions.
- Four categories: opening, middlegame, pawn structure, and endgame.
- Each FEN is played twice: evaluator A as White, then evaluator A as Black.
- 32 games total, arranged as 16 color-swapped pairs.
- Default node budget: 50,000 per move; default game cap: 200 plies.
- The output records suite version, pair number, position ID, category, exact
  FEN, outcome, end reason, plies, and per-evaluator search counters.

The suite is hand-curated and intentionally deterministic. Its positions are
not a random or statistically representative sample, and the synthetic
middlegame/pawn-structure positions are not claimed to be historically
reachable game snapshots. The runtime checks FEN syntax, basic position
consistency, that the side which just moved is not in check, and that each
position is nonterminal. These checks do not prove full historical
reachability or full FIDE legality.

The suite avoids duplicate position identities. It does not turn the 32 games
into 32 independent samples: the two games in each pair share a starting
position, and the 16 positions were selected by design. Report paired results
by position/category as well as aggregate W/D/L. Treat the suite as a broader
diagnostic than the repeated-start pilot, not as a definitive strength rating.

## Reported measurements

Each game reports its pair number, position ID, category, exact FEN, evaluator
A's color, outcome, end reason, plies, and per-evaluator nodes, elapsed
nanoseconds, search count, and mean completed depth. Truncated games remain
visible and are not silently folded into the draw count.

## Interpretation

A/B outcomes from this suite are evidence about these fixed positions and this
specific search budget only. Preserve the exact commit, suite version, FENs,
evaluator definitions, node budget, adjudication policy, and runtime metadata
with every experiment. Do not tune weights against this suite and then use the
same suite as an unbiased final validation set.
