"""Recompute the filtered proposals, integer slacks and all-topology receipts."""

import argparse
import ctypes
import itertools
from collections import Counter
from pathlib import Path
from tempfile import TemporaryDirectory

import construct_points_check as checker
import construct_records_bank as banks
import numpy as np
import response_proof
from construct_records import history
from flow_shape_check import sankoff
from frontier_actions import digest, require, table
from resume_bridge import ptr
from resume_bridge_cap import SHIFT, paths
from shift_records import inputs


def pairs(library):
    """Compare every nontrivial three-by-three occupancy mask with direct Sankoff."""
    f = ctypes.CDLL(str(library.resolve())).pairs
    panel = np.zeros(4, np.int32)
    cells = list(itertools.product(range(3), repeat=2))[1:]
    count = 0
    for tips in range(3, 8):
        for words in itertools.combinations(cells, tips):
            observed = np.ascontiguousarray(np.array(words, dtype=np.uint8).T)
            floor = sum(len(set(row) - {0}) for row in observed)
            best = int(sankoff(words, [0, 0]).sum(axis=1).min()) - floor
            offered = f(tips, 2, ptr(observed), ptr(panel))
            require(best == (int(panel[2]) if offered else 0), (words, best, panel))
            count += 1
    print(count, "pair masks checked", flush=True)


def cubes(library):
    """Check all cube masks and primitive positive normals up to factor 3."""
    f = ctypes.CDLL(str(library.resolve())).projected_facet
    normals = [
        v for v in itertools.product(range(1, 4), repeat=3) if np.gcd.reduce(v) == 1
    ]
    count = 0
    for m in range(1, 256, 2):
        words = [[(j >> k) & 1 for k in range(3)] for j in range(1, 8) if m & (1 << j)]
        facets = []
        if len(words) >= 3 and np.min(np.sum(words, axis=0)):
            costs = np.unique(sankoff(words, [0] * 3) - 1, axis=0)
            for w in normals:
                score = costs @ w
                h = int(score.min())
                if h and np.linalg.matrix_rank(costs[score == h]) == 3:
                    facets.append((w, h))
        v = f(m)
        expected = []
        if v:
            a = [1, 1, 1]
            if v < 0:
                a[-v - 1] = 2
            expected.append((tuple(a), v if v > 0 else 3))
        require(facets == expected, (m, facets, expected))
        count += len(facets)
    print("128 polarized masks,", count, "positive facets", flush=True)


def reprice(name, folder, x):
    obs, ref = checker.observations(name)
    cache, widths, slacks = {}, Counter(), Counter()
    pool = (folder / "pool.txt").read_text().splitlines()
    require(pool[0] == f"PROJECTIONS1 {len(ref)} {len(pool) - 1}", "header")
    for line in pool[1:]:
        kind, *items = line.split()
        tips, length, h, *v = map(int, items)
        require(kind == "Q" and length in (2, 3, 4), "proposal")
        terms = tuple(banks.pairs(v[tips:], length))
        k = ("q", (tuple(v[:tips]), terms))
        a, b = checker.price(k, obs, ref, cache)
        require(b == h, "projected debit")
        widths[length] += 1
        slacks[sum(w * int(x[i - 1]) for i, w in a.items()) - h] += 1
    stats = dict(
        t.split("=", 1) for t in (folder / "stdout").read_text().split() if "=" in t
    )
    violated = sum(v for k, v in slacks.items() if k < 0)
    require(int(stats["proj_violating"]) == violated, "violations")
    require(int(stats["proj_tight"]) == slacks[0], "tight rows")
    require(int(stats["proj_kept"]) == sum(widths.values()), "accepted rows")
    return {
        "pairs": widths[2],
        "triples": widths[3],
        "four": widths[4],
        "violated": violated,
        "tight": slacks[0],
    }


def verify(q, check):
    b = q / "bridge"
    code = q.parent / SHIFT / "final/install/bin/larch3"
    specs = {s["case"]: s for s in inputs(q.parent)}
    records = []
    for name, owner, expected in [
        ("d1", "d1first", 11008),
        ("d1", "rational/d1plus", 11012),
        ("d1", "rational/d1star", 11014),
        ("d7", "d7", 4212),
        ("d7", "d7star", 4217),
    ]:
        path = b / owner
        base, point = paths(q, name)
        folder = b / path.name
        require(digest(base / "bank.txt") == digest(folder / "base.txt"), "bank")
        require(digest(point) == digest(folder / "point.txt"), "point")
        src, proof = path / "source.pb", path / "proof.txt"
        require(
            digest(src) == digest(folder / "source.pb") == digest(base / "source.pb"),
            "source",
        )
        bank = banks.load(base / "bank.txt")
        x = banks.decode(point.read_bytes(), b"POINTS2")
        goal = int(bank.verify(x)[0])
        prices = reprice(name, folder, x[0])
        with TemporaryDirectory() as temp:
            out = Path(temp)
            (out / "logs").mkdir()
            v = history.verify(
                b, code, out, specs[name], owner, digest(src), digest(proof)
            )
        audit = response_proof.audit(src, proof)
        require(audit["lower"] == v["lower"] == expected, "proof mismatch")
        records.append(
            dict(
                case=name,
                owner=owner,
                point=goal,
                **prices,
                lower=expected,
                pool=digest(folder / "pool.txt"),
                proof=digest(proof),
            )
        )
    target = b / "verified.tsv"
    table(target, records, check=check or target.exists())


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("archive", type=Path)
    cli.add_argument("--check", action="store_true")
    cli.add_argument("--library", type=Path)
    args = cli.parse_args()
    if args.library:
        pairs(args.library)
        cubes(args.library)
    verify(args.archive.resolve(), args.check)
