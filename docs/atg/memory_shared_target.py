"""Exploratory cohort of d4 quadruples focused on changed pair endpoints."""

import argparse
from itertools import combinations
from pathlib import Path

import numpy as np

from frontier_actions import require, table
from memory_shared_blocks import Oracle, prepare, save
from memory_shared_diagram import panel, price
from memory_shared_grade import rank


def run(root, check):
    folder = root / "shared/d4"
    ref, tips, graphs, active, lo, _hi, _literal = prepare(root, "d4")
    owners = {
        arm: Oracle(root / "shared/block.so", graph, ref, tips, active)
        for arm, graph in graphs.items()
    }
    cost = lo[active]
    n = len(active)
    pair = np.load(folder / "block2.npz")
    mod = pair["base"] > pair["release"]
    rows = panel(n, 2)
    amount = np.bincount(rows[mod].ravel(), minlength=n)
    indices = np.sort(np.argsort(-amount, kind="stable")[:72])
    query = indices[panel(len(indices), 4)].astype(np.int32)
    print(
        "sites",
        n,
        "changed endpoints",
        np.count_nonzero(amount),
        "selected",
        len(indices),
        "rows",
        len(query),
        flush=True,
    )
    lib = root / "shared/diagram.so"
    result = {}
    for arm in owners:
        with np.load(folder / f"{arm}_diagram.npz") as data:
            result[arm] = price(lib, data, query)
    base, release = result.values()
    floor = cost[query].sum(axis=1)
    donor = np.load(folder / "donor.npz")["score"][active][query].sum(axis=1)
    union = np.minimum(base, donor)
    require(np.all(floor <= release) and np.all(release <= union), "nested prices")
    novel = base > release
    pure = base > floor
    for k in (2, 3):
        data = np.load(folder / f"block{k}.npz")
        b, a = data["base"], data["release"]
        for sites in combinations(query.T, k):
            ids = rank(n, sites)
            novel &= b[ids] == a[ids]
            pure &= b[ids] == sum(cost[site] for site in sites)
    result["indices"] = indices
    rows = [
        {
            "active": n,
            "columns": len(indices),
            "endpoints": np.count_nonzero(amount),
            "rows": len(query),
            "lower": (base > release).sum(),
            "beats_union": (union > release).sum(),
            "new_order": novel.sum(),
            "new_order_beats_union": (novel & (union > release)).sum(),
            "strict": pure.sum(),
            "resolved": (pure & (release == floor)).sum(),
            "resolved_beats_union": (
                pure & (release == floor) & (union > release)
            ).sum(),
        }
    ]
    print(rows[0], flush=True)
    rng = np.random.default_rng(576789)
    for band in (
        base > release,
        novel,
        novel & (union > release),
        pure & (release == floor) & (union > release),
    ):
        pool = np.flatnonzero(band)
        for i in rng.choice(pool, min(len(pool), 6), replace=False):
            for arm, owner in owners.items():
                score, vector, selection = owner.solve(query[i])
                require(score == result[arm][i], "alternate oracle")
                result[f"{i}_{arm}_selection"] = selection
                result[f"{i}_{arm}_scores"] = vector
    save(folder / "target.npz", result, check)
    file = folder / "target.tsv"
    table(file, rows, check=check or file.exists())


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("archive", type=Path)
    parser.add_argument("--check", action="store_true")
    args = parser.parse_args()
    run(args.archive.resolve(), args.check)
