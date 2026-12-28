# Verification logs (target VM)

Raw logs from independent target-VM verification runs, saved so they can be
checked directly (e.g. by ChatGPT) instead of trusting summaries.

Environment for the target-VM runs documented here: device=CPU,
gpu_name=not_used, cuda_available=false, runtime_environment=systemd-nspawn,
AMD EPYC 9D25, GCC 13.3.0, Linux x86_64.

Metadata caveat: the tactical-suite JSONL files
`tactical-{material,material-pawn}-d{1,2,3,4}.jsonl` do not repeat the
environment fields or games_per_minute in their run_metadata records. Their
environment is documented by this README and the associated target-VM
validation report. Future JSONL runs should include
device/gpu_name/cuda_available/runtime_environment, and games_per_minute
where applicable, directly in run_metadata.

Regression baselines (Release): Perft d4 = 197281;
material Search d5 = 44503 nodes / b2b3 / +100;
material-pawn Search d5 = 88393 nodes / c2c3 / +106.

## Files

- pilot-match8-53afe39.txt — PR #13 pilot, 8 pairs from start position
  (deterministic repeats; all draws).
- suite-pilot-e2a585f.txt — PR #14 diverse suite pilot, 32 games,
  B 1 win / 31 draws.
- phase2e_audit.jsonl, suite-audit-19eedbe.txt — PR #16 repetition audit
  (HEAD 19eedbe), 32 games, same result as suite pilot.
- phase2e_b_baseline.*, phase2e_b_history_aware.* — PR #18 (HEAD 4fb88d4)
  baseline vs history-aware, 32 games each. History-aware:
  A 3 wins / B 12 wins / 14 draws / 3 truncated.
- history-audit.jsonl, candidate-audit.jsonl, phase2e_c_suite.txt —
  PR #20 (HEAD 5d7d92f) candidate diagnostics, 8 threefold roots,
  92 candidates all EXACT_FIXED_DEPTH.
- phase2ed_off_audit.jsonl, phase2ed_on_audit.jsonl,
  phase2ed_root_trace.jsonl, phase2ed_off.txt, phase2ed_on.txt —
  Phase 2E-D root trace (merge commit 8c45944; log commit label b65df7e).
  Diagnostics on/off identical move sequences (3174 plies).
  Root trace: 593 records = EXACT 102 / UPPER_BOUND 483 / INCOMPLETE 8.
- phase2ee_control.*, phase2ee_tiebreak.* — PR #23 (HEAD 207bae7)
  tie-break comparison, 32 games each; same W/D/L, threefold 8 -> 7.
- qs_control.*, qs_enabled.* — PR #26 (HEAD 2998b70) quiescence
  comparison without history-aware, 32 games each.
  QS nodes were 93% of total; mean depth 4.31 -> 3.68.
- tactical-material.jsonl, tactical-material-pawn.jsonl — PR #28
  (HEAD 0f5cf6e) tactical suite depth 4, pre-fixture-audit fixtures.
- tactical-{material,material-pawn}-d{1,2,3,4}.{jsonl,txt} — PR #30
  (HEAD f464081) corrected fixtures, depth 1-4 QS on/off comparison.

Note: endgame_03 ends in 1 ply by insufficient material in suite runs;
it is kept in logs but excluded from strength readings.
- phase2fg/results/ — PR #44 (HEAD f1171e5) Full QS vs Bounded QS cap4
  paired match, 768 games (Primary/Held-out x material/material-pawn,
  50000 nodes/move). cap4 scored 54.10% overall (+28.6 Elo point
  estimate; per-evaluator +24.5 / +32.7). See summary.md in that folder
  for pair-based intervals, colour/category breakdowns, and caveats.
