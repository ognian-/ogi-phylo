"""Replay d7 violation signatures for four historical 4246 relaxation points.

    python -B docs/atg/violation_d7.py /path/to/atg-reach.AOhb4FEy [--prior]

The optional sensitivity prepends four lower-cost points and uses the sibling
atg-resume.GAZBbePV archive. Each point satisfies its own pinned integer bank.
The common projection pool was adaptively collected. Withholding the last
point for ranking tests retrospective retrieval within this pool. It supplies
no prospective test of new row discovery or independent proof of optimality.
"""

import argparse
import json
from pathlib import Path

import construct_records_bank as banks
import numpy as np
from directed_oracle import native, parse_tree
from frontier_actions import digest, require
from reach_bridge_check import COLUMNS, POOLS, final_bank

SOURCE = "f55809af6148a7acd5fe52b5061b3629e52101905de433f39c8d3dabdd70afe3"
LATE = (
    (
        "cut",
        "bcd851a3b6dc2e06c1041438dd186c2b05c7efcd2b4195ef18cf77f8d31ac644",
        "end.npz",
        "8fdace27d41e8cb379db770dbd4dccea7f681c8139fb4f48dca71f26fb757d59",
    ),
    (
        "closed",
        "816fa9975b2c1cfa3253b17a01625b38451e40fbef2d8a0b4fee1e9edba17acc",
        "after.npz",
        "dfd312c4773d38e9fa6e7ea30451ef84a4fdd40c1ac8f4114ed748da003f8213",
    ),
    (
        "parity",
        "25fd8b11f741e59ce1ef6ab382643d7b33e19d0a7b4c9c24b96837075f5381f9",
        "parity.npy",
        "412c41271a86c3395117a2c9e4ca6efd70b812dbb72dfe626dc0a9fb0b4c2f10",
    ),
    (
        "win",
        "3b4bf67962c2b56337dea2fb844ab7296f998c2c19d42b574b9096c7de11582b",
        "survivor.txt",
        "4f5c4d5fabc432974eda60eb1a2c97f97a265a10b812ed35f55b1294d46c5197",
    ),
)
EARLY = (
    (
        "point.txt",
        "1540418f729557c83912e625297adfafcddd5016c01dfb22b74b87bcfd293ce6",
        4206,
    ),
    (
        "hunt.txt",
        "3f256ff1b62ec277a4d6f013b8d796aeb1eec59e576f24fd9f23601ad18a9804",
        4217,
    ),
    (
        "d7-cap.txt",
        "7ea73c424003fa7a444423d89cbeaa9b9db6788d4486163cab16b030025229b3",
        4218,
    ),
    (
        "projected.txt",
        "69ed6f2abbf1100e67e9cffa01f6ebd58b116d26e35161f1cff55e7dd16136a0",
        4218,
    ),
)


def pinned(path, sha):
    require(digest(path) == sha, f"archive changed at {path}")
    return path


def verify(bank, path, target):
    if path.suffix == ".txt":
        p = banks.decode(path.read_bytes(), b"POINTS2")
    else:
        # Stored LP outputs only nominate an integer. Recheck every row and
        # the objective by integer substitution, including auxiliary columns.
        if path.suffix == ".npz":
            with np.load(path, allow_pickle=False) as data:
                raw = data["p"]
        else:
            raw = np.load(path, allow_pickle=False)
        require(raw.shape == (21832,) and np.all(np.isfinite(raw)), "point")
        rounded = np.rint(raw)
        require(np.max(np.abs(raw - rounded)) < 1e-8, "fractional candidate")
        p = rounded.astype(np.int64)[None, :]
    require((bank.sites, bank.base, bank.columns) == (15585, 3076, 21832), "d7 bank")
    require(bank.verify(p).tolist() == [target], "integer objective")
    print(path.name, "bank rows", bank.rows.shape[0], "objective", target)
    return p[0]


def early_points(folder):
    old = folder.parents[1] / "atg-resume.GAZBbePV/bridge"
    star = old / "d7star"
    pinned(star / "source.pb", SOURCE)
    base = banks.load(
        pinned(
            star / "base.txt",
            "bf5828254d89a7aab63fd57f1cc46b3718e8081c7ff62dcc108c1b5c18a97d13",
        )
    )
    bank = banks.load(
        pinned(
            star / "bank.txt",
            "deb2e74f48c34d383e3f9df51d62d19ff969dc7e99f7527a1346ae36e58cf630",
        )
    )
    return [
        verify(base if i == 0 else bank, pinned(root / name, sha), score)
        for i, (root, (name, sha, score)) in enumerate(
            zip((star, folder, old, folder), EARLY, strict=True)
        )
    ]


def projections(folder):
    graph = native(pinned(folder / "done/d7/source.pb", SOURCE))
    obs, *_ = parse_tree(graph)
    require(len(obs) == 105 and len(graph.reference) == 15585, "d7 dimensions")
    x = np.tile([1 << b"ACGT".index(v) for v in graph.reference], (106, 1))
    for tip, entries in enumerate(obs.values(), start=1):
        for j, mask in entries:
            require(1 <= j <= x.shape[1] and mask in (1, 2, 4, 8), "d7 state")
            x[tip, j - 1] = mask
    floors = [len(set(col)) - 1 for col in x.T]
    require(sum(floors) == 3076, "d7 source baseline")
    rows = {}
    count = 0
    winner = (COLUMNS, 11)
    for name, (size, sha) in POOLS.items():
        pool = json.loads(pinned(folder / f"{name}.json", sha).read_bytes())
        require(len(pool) == size, name)
        for ordinal, (sites, rhs) in enumerate(pool):
            cols = tuple(sorted(sites))
            require(1 <= len(cols) <= 13 and len(set(cols)) == len(cols), "width")
            require(0 <= cols[0] <= cols[-1] < x.shape[1], "column")
            # Four bits per unambiguous mask, at most 52 bits per word.
            words = x[:, cols] @ (16 ** np.arange(len(cols), dtype=np.int64))
            debit = len(np.unique(words)) - 1 - sum(floors[j] for j in cols)
            require(type(rhs) is int and rhs == debit, "all-tip debit")
            key = (cols, rhs)
            require((key == winner) == ((name, ordinal) == ("short", 5967)), "winner")
            rows.setdefault(key, len(rows))
            count += 1
    require((count, len(rows)) == (24364, 23014), "pool size")
    print("verified all-tip proposals", count, "distinct inequalities", len(rows))
    return list(rows), rows[winner]


def report(signed, winner):
    v = signed.clip(min=0)
    h = (v > 0).astype(np.int64)
    require(np.flatnonzero(h[:, -1]).tolist() == [winner], "final singleton")
    print("V shape", v.shape, "winner signed deficits", signed[winner].tolist())
    print("point support overlap", (h.T @ h).tolist())
    print(
        "row support histogram",
        np.bincount(h.sum(axis=1), minlength=h.shape[1] + 1).tolist(),
    )
    print(
        "rank",
        np.linalg.matrix_rank(v),
        "singular values",
        np.linalg.svd(v, compute_uv=False),
    )
    # Reconstruction only. This fit sees the last point and cannot be
    # interpreted as a prediction of which row will be decisive.
    u, sigma, vt = np.linalg.svd(v, full_matrices=False)
    rank_three = (u[:, :3] * sigma[:3]) @ vt[:3, -1]
    print("rank-3 squared norm fraction", (sigma[:3] @ sigma[:3]) / (sigma @ sigma))
    print(
        "final violation",
        v[winner, -1],
        "reconstruction",
        rank_three[winner],
        "larger estimates",
        np.count_nonzero(rank_three > rank_three[winner] + 1e-10),
    )
    # Withhold the final column from all equivalence and ranking calculations.
    s, v, h = (a[:, :-1] for a in (signed, v, h))
    for name, data in [("binary", h), ("positive", v), ("signed", s)]:
        equal = np.all(data == data[winner], axis=1)
        print(name, "equal prior signatures including winner", int(equal.sum()))

    def rank(name, scores):
        # Descending one-based interval, absolute tolerance for numerical ties.
        delta = scores - scores[winner]
        lo = 1 + np.count_nonzero(delta > 1e-10)
        hi = np.count_nonzero(delta >= -1e-10)
        print(name, "winner rank", lo, hi)

    rank("support", h.sum(axis=1))
    rank("total deficit", v.sum(axis=1))
    rank("inverse support frequency", (h / h.sum(axis=0)).sum(axis=1))
    u, _, _ = np.linalg.svd(v, full_matrices=False)
    for k in (1, 2, 3):
        rank(f"rank-{k} leverage", (u[:, :k] ** 2).sum(axis=1))


def check(q, prior):
    folder = q / "bridge"
    rows, winner = projections(folder)
    points = []
    for stage, bank_sha, name, sha in LATE:
        bank = banks.load(pinned(folder / stage / "d7/bank.txt", bank_sha))
        print(stage, end=" ")
        points.append(verify(bank, pinned(folder / name, sha), 4246))
    final_bank(folder, points[-1][None, :], rows[winner][1])
    if prior:
        points = early_points(folder) + points
    p = np.stack(points)
    require(len(np.unique(p, axis=0)) == len(points), "repeated point")
    signed = np.stack([rhs - p[:, cols].sum(axis=1) for cols, rhs in rows])
    require(signed[winner, -4:].tolist() == [1, 1, -1, 1], "late deficits")
    report(signed[:, -4:], winner)
    if prior:
        report(signed, winner)


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("archive", type=Path)
    cli.add_argument(
        "--prior", action="store_true", help="also report the eight-point sensitivity"
    )
    args = cli.parse_args()
    check(args.archive.resolve(), args.prior)
