# Phase 2F-H F5 corpus protocol

F5 is a separately generated legal-playout corpus and must remain independent of F4.

- Master seed: 20261229 (F4: 20261228)
- Generator: 256 deterministic game seeds, up to 180 plies each
- Target: 384 unique nonterminal roots
- Primary: 256 roots; in_check 32, capture_rich 96, quiet 128
- Held-out: 128 roots; in_check 16, capture_rich 48, quiet 64
- Side-to-move is exactly balanced within every split/category quota.
- Root uniqueness is based on board, side-to-move, castling rights, and en-passant state.
- F5 validation rejects overlap with F4, invalid/terminal roots, category metadata errors, and quota imbalance.

Generate the corpus twice using `--generate-f5-position-corpus`; require byte-identical TSVs, record SHA-256 and row/category/side counts, and freeze the resulting file before any match. Run only the paired Full-QS vs cap4 protocol from `--qs-match-f5-suite` after exact-HEAD Release/Debug validation.
