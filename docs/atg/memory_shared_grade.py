"""Measure non-additive changes against the old grammar, donor and literal union."""

import argparse
from itertools import combinations
from math import comb
from pathlib import Path

import numpy as np

from frontier_actions import require, table
from memory_shared_blocks import Oracle, prepare, save
from memory_shared_diagram import panel


def rank(n, sites):
    """Lexicographic combination rank, broadcasting over vectors."""
    i, j, *tail = sites
    if not tail:
        return comb(n, 2) - (n - i) * (n - i - 1) // 2 + j - i - 1
    [k] = tail
    prefix = comb(n, 3) - (n - i) * (n - i - 1) * (n - i - 2) // 6
    return (
        prefix + (n - i - 1) * (n - i - 2) // 2 - (n - j) * (n - j - 1) // 2 + k - j - 1
    )


def grade(root, case, check):
    folder = root / "shared" / case
    ref, tips, graphs, active, lo, _hi, _literal = prepare(root, case)
    owners = {
        arm: Oracle(root / "shared/block.so", graph, ref, tips, active)
        for arm, graph in graphs.items()
    }
    site_cost = lo[active]
    n = len(active)
    donor = np.load(folder / "donor.npz")["score"][active]
    reports = []
    trials = []
    traces = {}
    summary = {}
    prior = {}
    for k in (2, 3, 4):
        rows = panel(n, k)
        data = np.load(folder / f"block{k}.npz")
        base, after = data["base"], data["release"]
        if k < 4 and case == "d3":
            for owner in owners:
                src = np.load(folder / f"{owner}.npz")
                other = src["pair"][tuple(rows.T)] if k == 2 else src["triples"]
                require(
                    np.array_equal(site_cost[rows].sum(axis=1) + other, data[owner]),
                    "block disagreement",
                )
        changed = base > after
        novel = changed.copy()
        repaired = np.zeros(len(rows), dtype=bool)
        pure = np.zeros(len(rows), dtype=bool)
        best = np.zeros(len(rows), dtype=bool)
        delta = base - after
        for start in range(0, len(rows), 250000):
            section = slice(start, start + 250000)
            query = rows[section]
            b, a = base[section], after[section]
            minimum = site_cost[query].sum(axis=1)
            union = np.minimum(b, donor[query].sum(axis=1))
            require(np.all(minimum <= a) and np.all(a <= union), "nested scores")
            best[section] = union > a
            repaired[section] = a == minimum
            pure[section] = b > minimum
            for width in range(2, k):
                mod, prev = prior[width]
                for selection in combinations(query.T, width):
                    ids = rank(n, selection)
                    novel[section] &= ~mod[ids]
                    pure[section] &= ~prev[ids]
        if k < 4:
            prior[k] = (changed, changed | ~repaired)
        counts = {
            "old_positive": (changed | ~repaired).sum(),
            "new_positive": (~repaired).sum(),
            "lower": changed.sum(),
            "union_beaten": best.sum(),
            "new_order": novel.sum(),
            "new_order_beats_union": (novel & best).sum(),
            "strict_conflict": pure.sum(),
            "resolved_strict_conflict": (changed & pure & repaired).sum(),
            "resolved_strict_beats_union": (changed & pure & repaired & best).sum(),
            "max_drop": delta.max(),
        }
        summary[k] = counts
        projected = {
            f"full_{name}": int(
                sum(
                    summary[w][name] * comb(len(ref) - n, k - w)
                    for w in range(2, k + 1)
                )
            )
            if len(rows) == comb(n, k)
            else ""
            for name in ("lower", "union_beaten")
        }
        reports.append(
            {
                "case": case,
                "order": k,
                "active": n,
                "rows": len(rows),
                **counts,
                **projected,
            }
        )
        print(reports[-1], flush=True)
        rng = np.random.default_rng(10773 + k)
        chosen = set(rng.choice(len(rows), 40, replace=False))
        for band in (changed, best, novel, novel & best, pure, changed & pure & best):
            pool = np.flatnonzero(band)
            if len(pool):
                chosen.update(rng.choice(pool, min(8, len(pool)), replace=False))
        for row in sorted(chosen):
            block = rows[row]
            result = {
                "case": case,
                "order": k,
                "row": row,
                "positions": ",".join(map(str, active[block] + 1)),
                "minima": site_cost[block].sum(),
                "donor": donor[block].sum(),
                "novel": int(novel[row]),
                "strict": int(pure[row]),
            }
            for arm, model in owners.items():
                cost, vector, selection = model.solve(block)
                require(cost == data[arm][row], "Sankoff/diagram mismatch")
                result[arm] = cost
                traces[f"{k}_{row}_{arm}_selection"] = selection
                traces[f"{k}_{row}_{arm}_scores"] = vector
            trials.append(result)
    save(folder / "crosscheck.npz", traces, check)
    for name, rows in (("grade", reports), ("trials", trials)):
        file = folder / f"{name}.tsv"
        table(file, rows, check=check or file.exists())


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("archive", type=Path)
    parser.add_argument("case", choices=("d3", "d4"))
    parser.add_argument("--check", action="store_true")
    args = parser.parse_args()
    grade(args.archive.resolve(), args.case, args.check)
