# Phase 2F-G: Full QS vs Bounded QS cap4 paired match

Target-VM run on 2026-12-28 JST at HEAD
`f1171e5a5c10c4b2eedf298552356d1450443cbd` (PR #44,
`phase/phase2f-g-paired-qs-match`, Draft/Open/Unmerged).

Regression on the same head: Release CTest 16/16, Debug CTest 16/16,
Perft d4 = 197281, material Search d5 = 44503 nodes / b2b3 / +100,
material-pawn Search d5 = 88393 nodes / c2c3 / +106.

Conditions: A = Full QS, B = Bounded QS cap4; same evaluator for both
players within a setting; 50000 nodes/move; max 200 plies; F4 corpus
Primary 128 positions and Held-out 64 positions, each played with colours
swapped. Four settings (2 splits x 2 evaluators), 768 games total. The
four settings ran in parallel on the 4-thread VM; the node budget is fixed,
so move choices are unaffected, but elapsed-time/NPS figures include
parallel contention. Environment: device=CPU, gpu_name=not_used,
cuda_available=false, runtime_environment=systemd-nspawn, AMD EPYC 9D25,
GCC 13.3.0, Release. Per-setting games_per_minute is in each JSONL
run_metadata record (2.58-3.89 under parallel execution).

## Results (B = cap4 perspective)

| Setting | Games | A wins | B wins | Draws | Truncated | B score | Elo (B-A) | Pair-based 95% Elo CI |
|---|---:|---:|---:|---:|---:|---:|---:|---:|
| Primary / material | 256 | 39 | 63 | 154 | 0 | 54.69% | +32.7 | [+18.6, +46.9] |
| Primary / material-pawn | 256 | 51 | 76 | 129 | 0 | 54.88% | +34.0 | [+15.8, +52.5] |
| Held-out / material | 128 | 16 | 19 | 93 | 0 | 51.17% | +8.1 | [-3.7, +20.0] |
| Held-out / material-pawn | 128 | 28 | 39 | 61 | 0 | 54.30% | +29.9 | [+4.1, +56.1] |
| All / material | 384 | 55 | 82 | 247 | 0 | 53.52% | +24.5 | [+14.2, +34.8] |
| All / material-pawn | 384 | 79 | 115 | 190 | 0 | 54.69% | +32.7 | [+17.8, +47.7] |
| Overall | 768 | 134 | 197 | 437 | 0 | 54.10% | +28.6 | [+19.5, +37.6] |

Confidence intervals treat each colour-swapped pair as one unit (pair score
fraction, normal approximation). The overall row reuses the same positions
across the two evaluators, so its interval is optimistic; the per-evaluator
rows are the cleaner reading. B never lost a pair outright: pair score
distribution overall was 0.25 x13, 0.50 x307, 0.75 x52, 1.00 x12.

## Breakdowns

Colour (B perspective): B as White 86W/77L/221D (51.17%, +8.1 Elo);
B as Black 111W/57L/216D (57.03%, +49.2 Elo). The asymmetry is driven by
black-to-move start positions: there B scored 59.07% as Black (moving
first) and 47.25% as White (moving second). White-to-move positions were
nearly symmetric (55.20% / 54.70%). This is a corpus interaction to note,
not a colour effect of cap4 itself; pairs remain colour-swapped.

Category (both evaluators, positions reused): capture_rich 79W/48L/161D
(55.38%, +37.5 Elo), in_check 28W/17L/51D (55.73%, +40.0 Elo),
quiet 90W/69L/225D (52.73%, +19.0 Elo). B led in every category.

End reasons overall: checkmate 331, threefold repetition 435,
insufficient material 2, truncated 0. Mean game length 28.0-33.3 plies
by setting.

## Search cost

Both players used the full 50000-node budget on essentially every search
(A 11673 searches, B 11713 searches; the difference is game length).
QS node share: A 95.43%, B 95.02%. Mean completed depth: A 3.321,
B 3.616 (+0.295). B cap hits: 37,247,034 total, about 3180 per search.
Elapsed time per player was similar (A 6993.9s, B 6920.8s summed across
settings, under 4-way parallel contention), so cap4's advantage at equal
nodes comes from converting QS nodes into main-search depth, not from
being faster per node.

## Reading

At equal node budget on this corpus, cap4 was stronger than Full QS in
all four settings, by about +25 to +33 Elo per evaluator, with
pair-based intervals excluding zero except Held-out/material alone.
This does not make cap4 equivalent to Full QS (F4 showed ~15% score
disagreement); it means the depth bought by truncating QS outweighed the
evaluation error at 50000 nodes/move for this engine. The corpus is
sampled from random legal games, not tournament positions, and the
black-to-move asymmetry above should be kept in mind before adopting
cap4 as a default. PR #44 remains Draft/Open/Unmerged; no default was
changed.
