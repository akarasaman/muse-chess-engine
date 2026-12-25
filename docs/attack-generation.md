# Geometric Attack Generation

Attack maps represent geometric attacks, not legal moves. Pinned pieces still attack squares. Pawn attacks are diagonal only; pawn pushes are excluded. Sliding attacks include the first occupied square and stop beyond it. Castling and en-passant metadata do not affect attacks.

`AttackMap` stores color unions, per-piece-type unions, and the number of individual attackers on each square.

Precondition: piece bitboards do not overlap and enum values are valid. This module does not validate or repair Position objects. `attacks_from` returns zero for empty or out-of-range squares; query methods return false/zero for out-of-range squares.

Leapers use bounded coordinate offsets. Bishops, rooks, and queens use ray walks. Aggregation iterates set bits in per-color/per-type bitboards.

Tests cover fixed expected sets, pinned pieces, aggregation invariants, existing attack-detector differential checks, and deterministic random legal play.
