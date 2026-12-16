"""Bound the response of larger blocks at full optimality from singles and pairs."""

import argparse
from itertools import combinations
from pathlib import Path
from time import perf_counter

import numpy as np

from active_shared_run import evaluate, proposals
from frontier_actions import require, table
from memory_shared_blocks import prepare, save


def profile(model, b, offset):
    choices = model.trace(b, model.root)
    values = []
    for cost, u in model.terms:
        while u:
            k = choices[model.order[model.rank[u]]]
            extra, u = model.branches[u][k]
            cost += extra
        values.append(cost)
    require(sum(values) + offset == model.full, "uncompensated profile")
    return np.array(values, dtype=np.int32)


def bank(model, offset, pairs, expected, donors):
    n = len(model.terms)
    # Share a growing transposed array, evaluating a new trace only when
    # every stored full-optimal witness misses this singleton or pair value.
    store = np.empty((n, 128), dtype=np.int32)
    count = 0

    def add(row):
        nonlocal store, count
        if count == store.shape[1]:
            store = np.pad(store, ((0, 0), (0, count)))
        store[:, count] = row
        count += 1

    add(profile(model, 0, offset))
    for donor in donors:
        add(donor)
    for i, (base, b) in enumerate(model.terms):
        target = base + model.gap(b, model.root)
        if store[i, :count].min() > target:
            add(profile(model, b, offset))
        require(store[i, :count].min() == target, "wrong singleton cover")
    first = count
    for (i, j), target in zip(pairs, expected, strict=True):
        if (store[i, :count] + store[j, :count]).min() > target:
            _, b = model.total((model.terms[i], model.terms[j]))
            add(profile(model, b, offset))
        require(
            (store[i, :count] + store[j, :count]).min() == target, "wrong pair cover"
        )
    return store[:, :count].copy(), first


def bracket(rows, unconditional, vectors, exact_pairs):
    # Every pair inequality imposes a necessary sum of excesses on its
    # endpoints. Sum disjoint inequalities or half an odd cycle and ceil.
    n = len(vectors)
    single = vectors.min(axis=1)
    pairs = np.zeros((n, n), dtype=np.int32)
    ix = np.triu_indices(n, 1)
    pairs[ix] = exact_pairs - single[ix[0]] - single[ix[1]]
    require(np.all(pairs >= 0), "pair inequalities")
    lower = single[rows].sum(axis=1)
    first = np.maximum(lower, unconditional)
    indices = range(rows.shape[1])
    coeff = {(i, j): pairs[rows[:, i], rows[:, j]] for i, j in combinations(indices, 2)}
    gain = np.maximum.reduce(list(coeff.values()))
    for i, j, k in combinations(indices, 3):
        gain = np.maximum(gain, (coeff[i, j] + coeff[j, k] + coeff[i, k] + 1) // 2)
    if rows.shape[1] == 4:
        for i, j, k, l in ((0, 1, 2, 3), (0, 2, 1, 3), (0, 3, 1, 2)):
            gain = np.maximum(gain, coeff[i, j] + coeff[k, l])
    lower = np.maximum(unconditional, lower + gain)
    upper = np.empty(len(rows), dtype=np.int32)
    step = max(1, 2_000_000 // vectors.shape[1])
    for start in range(0, len(rows), step):
        cols = rows[start : start + step].T
        total = vectors[cols[0]].copy()
        for col in cols[1:]:
            total += vectors[col]
        upper[start : start + step] = total.min(axis=1)
    return first, lower, upper


def execute(archive, case, check):
    start = perf_counter()
    folder = archive / "shared" / case
    ref, tips, graphs, active, lo, _hi, _literal = prepare(archive, case)
    pair = np.load(folder / "block2.npz")
    indices = np.searchsorted(active + 1, pair["positions"])
    require(
        np.array_equal(indices, np.array(np.triu_indices(len(active), 1)).T),
        "pair order",
    )
    banks = {}
    whole = int(lo.sum() - lo[active].sum())
    for arm, label in (("base", "union"), ("release", "merged")):
        _, m = evaluate(archive, graphs[arm], ref, tips, active, lo)
        ties = pair[arm if arm == "base" else "merged"]
        vectors, first = bank(m, whole, indices, ties[:, 0] + ties[:, 2], [])
        if arm == "base":
            extras = [
                v[active]
                for v in proposals(archive, case, ref, tips)
                if v.sum() == m.full
            ]
            if extras:
                vectors = np.column_stack([*extras, vectors])
                first += len(extras)
        banks[label] = vectors, first
        print(case, label, first, vectors.shape, perf_counter() - start, flush=True)
    save(folder / "bank.npz", {label: x for label, (x, _) in banks.items()}, check)
    reports = []
    for k in (3, 4):
        data = np.load(folder / f"block{k}.npz")
        rows = np.searchsorted(active + 1, data["positions"])
        evidence = {}
        for label, (vectors, first) in banks.items():
            prices = pair[label]
            a, q, r = data[label].T
            first_floor, lower, upper = bracket(
                rows, a, vectors, prices[:, 0] + prices[:, 2]
            )
            require(
                np.all(first_floor <= lower)
                and np.all(lower <= a + r)
                and np.all(upper >= a + r),
                "invalid bounds",
            )
            evidence[label + "_lower"] = lower
            evidence[label + "_upper"] = upper
            reports.append(
                {
                    "case": case,
                    "order": k,
                    "arm": label,
                    "rows": len(rows),
                    "single_profiles": first,
                    "pair_profiles": vectors.shape[1],
                    "exact": (lower == upper).sum(),
                    "possible": (q == 0).sum(),
                    "witnessed": (upper == a).sum(),
                    "penalty_single": (first_floor > a).sum(),
                    "penalty_pair": (lower > a).sum(),
                    "unresolved": ((lower == a) & (upper > a)).sum(),
                    "lb_tight": (lower == a + r).sum(),
                    "ub_tight": (upper == a + r).sum(),
                }
            )
            print(reports[-1], perf_counter() - start, flush=True)
        save(folder / f"cover{k}.npz", evidence, check)
    path = folder / "cover.tsv"
    table(path, reports, check=check or path.exists())


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("archive", type=Path)
    cli.add_argument("case", choices=("d3", "d4"))
    cli.add_argument("--check", action="store_true")
    args = cli.parse_args()
    execute(args.archive.resolve(), args.case, args.check)
