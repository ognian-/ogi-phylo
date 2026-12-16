"""Reconstruct compensated witnesses and test all rooted subtree regrafts."""

import argparse
import ctypes
from hashlib import sha256
from pathlib import Path
from time import perf_counter

import numpy as np

from active_shared import MEMORY
from active_shared_run import evaluate
from frontier_actions import require, table
from memory_shared_blocks import prepare, save
from survive_predict import read_rows


def extract(oracle, choices):
    require(len(choices) == len(oracle.slot) - 1, "choice count")

    def visit(v):
        if oracle.tip[v] > 0:
            return int(oracle.tip[v] - 1)
        children = []
        for j in range(oracle.node[v], oracle.node[v + 1]):
            r = oracle.slot[j] + choices[j]
            require(
                oracle.slot[j] <= r < oracle.slot[j + 1], "unavailable slot alternative"
            )
            children.append(visit(oracle.child[r]))
        return tuple(children)

    [tree] = visit(oracle.n - 1)
    return tree


def binary(t):
    if isinstance(t, int):
        return t
    row = list(map(binary, t))
    while len(row) > 2:
        row.append((row.pop(), row.pop()))
    return tuple(row)


def score(tree, observations):
    total = np.zeros(observations.shape[1], dtype=np.int32)
    seen = set()

    def f(t):
        if isinstance(t, int):
            require(t not in seen and 0 <= t < len(observations) - 1, "leaf coverage")
            seen.add(t)
            return observations[t]
        if len(t) == 2:
            a, b = map(f, t)
            common = a & b
            total[:] += common == 0
            return np.where(common, common, a | b)
        terms = np.array(list(map(f, t)))
        counts = np.array([np.count_nonzero(terms & i, axis=0) for i in (1, 2, 4, 8)])
        peak = counts.max(axis=0)
        total[:] += len(t) - peak
        return sum((c == peak).astype(np.uint8) << i for i, c in enumerate(counts))

    total[:] += (f(tree) & observations[-1]) == 0
    require(len(seen) == len(observations) - 1, "incomplete tree")
    return total


def pack(obs):
    counts = np.array([np.count_nonzero(obs == x, axis=0) for x in (1, 2, 4, 8)])
    require(np.all(counts.sum(axis=0) == len(obs)), "ambiguous bases")
    useful = (counts >= 2).sum(axis=0) >= 2
    sites = int(useful.sum())
    cols = max(64, (sites + 63) // 64 * 64)
    data = np.ones((len(obs), cols), dtype=np.uint8)
    data[:, :sites] = obs[:, useful]
    return np.ascontiguousarray(
        np.stack(
            [
                np.packbits((data & x) != 0, axis=1).view(np.uint64)
                for x in (1, 2, 4, 8)
            ],
            axis=2,
        )
    ), sites


def arrays(tree, n):
    l, r = [-1] * n, [-1] * n
    nodes = list(range(n))

    def visit(t):
        if isinstance(t, int):
            return t
        a, b = map(visit, t)
        l.append(a)
        r.append(b)
        nodes.append(t)
        return len(l) - 1

    require(visit(tree) == 2 * n - 2, "tip count")
    return np.array(l, dtype=np.int32), np.array(r, dtype=np.int32), nodes


def enumerate_spr(lib, tree, bits):
    n = len(bits) - 1
    left, right, nodes = arrays(tree, n)
    out = np.empty((2 * n - 2, 2 * n - 1), dtype=np.int32)
    fn = ctypes.CDLL(str(lib)).all_spr
    ptr = np.ctypeslib.ndpointer
    vec = ptr(dtype=np.int32, ndim=1, flags="C_CONTIGUOUS")
    fn.argtypes = [
        ctypes.c_int,
        ctypes.c_int,
        vec,
        vec,
        ptr(dtype=np.uint64, ndim=3, flags="C_CONTIGUOUS"),
        ptr(dtype=np.int32, ndim=2, flags="C_CONTIGUOUS"),
    ]
    fn.restype = ctypes.c_int
    require(
        bits.shape[2] == 4 and fn(n, bits.shape[1], left, right, bits, out) == 0,
        "failed regraft",
    )
    return nodes, out


def regraft(tree, subtree, target):
    # Test the target before suppression. It may be an ancestor of the cut.
    def visit(t):
        if t == subtree:
            return None
        if isinstance(t, int):
            result = t
        else:
            a, b = map(visit, t)
            result = a if b is None else b if a is None else (a, b)
        return (subtree, result) if t == target else result

    return visit(tree)


def panels(folder, active, case):
    rows = []
    for k in (2, 3, 4):
        data = np.load(folder / f"block{k}.npz")
        positions = data["positions"]
        before, _, ex = data["union"].T
        after, loss, margin = data["merged"].T
        cheaper = before > after
        hidden = (before == after) & (ex > margin)
        bands = [
            ("flat", hidden),
            ("new", cheaper & (loss == 0)),
            ("partial", cheaper & (loss > 0) & (before + ex > after + margin)),
        ]
        for label, valid in bands:
            ids = np.flatnonzero(valid)
            if not len(ids):
                continue
            order = np.argsort(
                -(before[ids] + ex[ids] - after[ids] - margin[ids]), kind="stable"
            )
            for i in ids[order[:128]]:
                block = np.searchsorted(active + 1, positions[i])
                require(np.array_equal(active[block] + 1, positions[i]), "bad columns")
                rows.append((label, k, int(i), block, (after[i], loss[i], margin[i])))
    return rows


def readback(folder, case, archive, check):
    rows = []
    tables = {}
    for k in (2, 3, 4):
        data = np.load(folder / f"block{k}.npz")
        tables[k] = {
            tuple(row): vals
            for row, vals in zip(data["positions"], data["merged"], strict=True)
        }
    for row in read_rows(archive.parent / MEMORY / "shared" / case / "witness.tsv"):
        if row["better_than_union"] != "1":
            continue
        coords = tuple(map(int, row["positions"].split(",")))
        best, loss, extra = tables[len(coords)][coords]
        require(
            int(row["release"]) == best
            and int(row["full_score"]) >= int(row["incumbent"]) + loss,
            "earlier witness",
        )
        rows.append(
            {
                **row,
                "compensated": int(row["incumbent"]) + loss,
                "full_tied": best + extra,
            }
        )
    file = folder / "challenge.tsv"
    table(file, rows, check=check or file.exists())


def run(archive, case, count, check):
    begin = perf_counter()
    folder = archive / "shared" / case
    ref, tips, graphs, active, lo, _hi, _literal = prepare(archive, case)
    observations = np.vstack([*(tips[t] for t in sorted(tips)), ref])
    bits, sites = pack(observations)
    readback(folder, case, archive, check)
    oracle, model = evaluate(archive, graphs["release"], ref, tips, active, lo)
    rows = panels(folder, active, case)
    groups = sorted({(label, k) for label, k, _, _, _ in rows})
    trials = []
    seen = set()
    traces = {}
    work = [("control", 0, -1, None, None)]
    for j in range(128):
        for label, k in groups:
            part = [r for r in rows if r[:2] == (label, k)]
            if j < len(part):
                work.append(part[j])
    rng = np.random.default_rng(8644)
    for label, k, i, block, expected in work:
        b = 0 if block is None else model.total([model.terms[x] for x in block])[1]
        choices = model.trace(b, model.root)
        t = extract(oracle, choices)
        shape = binary(t)
        if shape in seen:
            continue
        seen.add(shape)
        original = score(t, observations)
        start = score(shape, observations)
        require(
            int(original.sum()) == model.full and start.sum() <= model.full,
            "trace error",
        )
        if block is not None:
            price, loss, margin = expected
            require(
                int(original[active[block]].sum()) == price + margin,
                "block trace error",
            )
            if loss:
                exact = extract(oracle, model.trace(model.root, b))
                vector = score(exact, observations)
                require(
                    int(vector.sum()) == model.full + loss
                    and int(vector[active[block]].sum()) == price,
                    "dual trace error",
                )
        nodes, moves = enumerate_spr(archive / "shared/spr.so", shape, bits)
        valid = moves < np.iinfo(np.int32).max
        candidates = np.flatnonzero(valid)
        best = int(moves.min())
        winner = int(moves.argmin())
        for ordinal in (winner, *rng.choice(candidates, 2, replace=False)):
            cut, target = np.unravel_index(ordinal, moves.shape)
            w = regraft(shape, nodes[cut], nodes[target])
            require(
                score(w, observations).sum() == start.sum() + int(moves[cut, target]),
                "regraft validation",
            )
        key = f"w{len(trials)}"
        traces[key] = choices
        if int(start.sum()) + best < model.full:
            cut, target = np.unravel_index(winner, moves.shape)
            w = regraft(shape, nodes[cut], nodes[target])
            traces[key + "_winner"] = np.stack(arrays(w, len(tips))[:2])
        trials.append(
            {
                "case": case,
                "key": key,
                "family": label,
                "order": k,
                "row": i,
                "score": model.full,
                "refined": int(start.sum()),
                "informative": sites,
                "moves": len(candidates),
                "strict": np.count_nonzero(moves < 0),
                "neutral": np.count_nonzero(moves == 0),
                "best": int(start.sum()) + best,
                "winner": winner,
                "sha256": sha256(moves.tobytes()).hexdigest(),
            }
        )
        print(trials[-1], perf_counter() - begin, flush=True)
        if len(trials) >= count:
            break
    save(folder / f"spr{count}.npz", traces, check)
    path = folder / f"spr{count}.tsv"
    table(path, trials, check=check or path.exists())


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("archive", type=Path)
    cli.add_argument("case", choices=("d3", "d4"))
    cli.add_argument("--count", type=int, default=12)
    cli.add_argument("--check", action="store_true")
    args = cli.parse_args()
    run(args.archive.resolve(), args.case, args.count, args.check)
