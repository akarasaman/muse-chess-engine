#!/usr/bin/env python3
"""Validate and freeze F6 TSV artifacts with a deterministic SHA-256 manifest."""
from __future__ import annotations
import argparse
import csv
import hashlib
import json
from collections import Counter
from pathlib import Path

POSITION_HEADER = ["id", "split", "category", "phase", "seed", "game_index", "ply",
                   "side_to_move", "in_check", "material", "fen"]
GAME_HEADER = ["split", "seed", "game_index"]

def read_tsv(path: Path, header: list[str]) -> list[dict[str, str]]:
    with path.open("r", encoding="utf-8", newline="") as stream:
        reader = csv.DictReader(stream, delimiter="\t")
        # F5 artifacts predate the F6 exporter and use the same named
        # columns in a different order (split,id,...). DictReader maps by
        # field name, so accept a permutation while rejecting missing,
        # duplicate, or unexpected columns.
        if (reader.fieldnames is None or len(reader.fieldnames) != len(header)
                or set(reader.fieldnames) != set(header)):
            raise ValueError(f"{path}: unexpected TSV header")
        rows = list(reader)
    if any(None in row for row in rows):
        raise ValueError(f"{path}: malformed row")
    return rows

def sha256(path: Path) -> str:
    digest = hashlib.sha256()
    with path.open("rb") as stream:
        for chunk in iter(lambda: stream.read(1024 * 1024), b""):
            digest.update(chunk)
    return digest.hexdigest()

def position_identity(fen: str) -> str:
    fields = fen.split()
    if len(fields) != 6:
        raise ValueError("FEN must have six fields")
    return " ".join(fields[:4])

def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("--positions", type=Path, required=True)
    parser.add_argument("--games", type=Path, required=True)
    parser.add_argument("--output", type=Path, required=True)
    parser.add_argument("--f5", type=Path)
    args = parser.parse_args()

    positions = read_tsv(args.positions, POSITION_HEADER)
    games = read_tsv(args.games, GAME_HEADER)
    if len(positions) != 384 or len(games) != 512:
        raise ValueError("F6 requires exactly 384 positions and 512 source games")

    game_keys = {(row["seed"], row["game_index"]) for row in games}
    if len(game_keys) != 512:
        raise ValueError("duplicate F6 source-game identifier")
    primary = {(r["seed"], r["game_index"]) for r in games if r["split"] == "primary"}
    heldout = {(r["seed"], r["game_index"]) for r in games if r["split"] == "heldout"}
    if len(primary) != 256 or len(heldout) != 256 or primary & heldout:
        raise ValueError("F6 source-game split must be disjoint 256/256")

    ids = [r["id"] for r in positions]
    identities = [position_identity(r["fen"]) for r in positions]
    if len(set(ids)) != 384 or len(set(identities)) != 384:
        raise ValueError("duplicate F6 position ID or position identity")

    counts = Counter((r["split"], r["category"], r["side_to_move"]) for r in positions)
    expected = {
        ("primary", "in_check", "white"): 16, ("primary", "in_check", "black"): 16,
        ("primary", "capture_rich", "white"): 48, ("primary", "capture_rich", "black"): 48,
        ("primary", "quiet", "white"): 64, ("primary", "quiet", "black"): 64,
        ("heldout", "in_check", "white"): 8, ("heldout", "in_check", "black"): 8,
        ("heldout", "capture_rich", "white"): 24, ("heldout", "capture_rich", "black"): 24,
        ("heldout", "quiet", "white"): 32, ("heldout", "quiet", "black"): 32,
    }
    if counts != Counter(expected):
        raise ValueError("F6 split/category/side quota mismatch")

    for row in positions:
        key = (row["seed"], row["game_index"])
        allowed = primary if row["split"] == "primary" else heldout if row["split"] == "heldout" else set()
        if key not in allowed:
            raise ValueError(f"position provenance outside declared split: {row['id']}")

    f5_overlap = None
    if args.f5:
        f5_rows = read_tsv(args.f5, POSITION_HEADER)
        f5_ids = {position_identity(row["fen"]) for row in f5_rows}
        overlap = sorted(set(identities) & f5_ids)
        if overlap:
            raise ValueError(f"F6/F5 position overlap: {len(overlap)}")
        f5_overlap = 0

    manifest = {
        "schema_version": 1,
        "corpus": "F6",
        "master_seed": 20261230,
        "source_games": {"total": 512, "primary": 256, "heldout": 256},
        "positions": {"total": 384, "primary": 256, "heldout": 128},
        "position_identity": "first_four_fen_fields",
        "files": {
            args.positions.name: {"sha256": sha256(args.positions), "rows": len(positions)},
            args.games.name: {"sha256": sha256(args.games), "rows": len(games)},
        },
        "f5_overlap_count": f5_overlap,
        "quota_counts": {"/".join(key): value for key, value in sorted(counts.items())},
    }
    args.output.write_text(json.dumps(manifest, indent=2, sort_keys=True) + "\n", encoding="utf-8")
    print(f"F6 freeze manifest written: {args.output}")
    print(f"positions_sha256={manifest['files'][args.positions.name]['sha256']}")
    print(f"games_sha256={manifest['files'][args.games.name]['sha256']}")
    print(f"f5_overlap_count={f5_overlap if f5_overlap is not None else 'NOT_RUN'}")
    return 0

if __name__ == "__main__":
    raise SystemExit(main())
