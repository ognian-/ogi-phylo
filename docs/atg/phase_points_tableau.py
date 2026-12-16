"""Look for integer row combinations along a sparse fractional tableau."""

import argparse
import json
from fractions import Fraction
from math import ceil, lcm
from pathlib import Path
from random import Random

from scipy.optimize._highspy._core import _Highs

import adapt_pack as pack
import phase_points_cliques as cliques
from flow_records import require


def add(a, b, m):
    for k, c in b.items():
        v = a.get(k, 0) + m * c
        if v:
            a[k] = v
        else:
            a.pop(k, None)


def reduce(rows, prices, seed, cap=64):
    active = [v for v in prices if prices[v] > 1e-8]
    rng = Random(seed)
    rng.shuffle(active)
    index = {v: i for i, v in enumerate(active)}
    items = []
    for k, (a, b) in rows.items():
        if k[0] == "g":
            continue
        support = {index[j]: Fraction(c) for j, c in a.items() if j in index}
        if not support or len(support) > cap:
            continue
        gap = sum(float(c) * prices[active[j]] for j, c in support.items()) - float(b)
        if gap > 1e-6:
            continue
        d = pack.hr.scaled(a, b)
        items.append(
            (
                len(support),
                rng.random(),
                {j: c * d for j, c in support.items()},
                {k: Fraction(1)},
            )
        )
    pivots = {}
    for _, __, r, comb in sorted(items):
        while r and len(comb) <= cap:
            j = min(r)
            c = r.pop(j)
            if j not in pivots:
                pivots[j] = (
                    {k: w / c for k, w in r.items()},
                    {k: w / c for k, w in comb.items()},
                )
                break
            v, recipe = pivots[j]
            add(r, v, -c)
            add(comb, recipe, -c)
    candidates = {}
    for j in sorted(pivots, reverse=True):
        row, comb = pivots[j]
        for k in sorted(row):
            if len(comb) > cap:
                break
            if k not in pivots or k not in row:
                continue
            u, other = pivots[k]
            m = row.pop(k)
            add(row, u, -m)
            add(comb, other, -m)
        if len(comb) > cap:
            continue
        d = lcm(*(c.denominator for c in comb.values()))
        if d < 2 or d > 10**8:
            continue
        for sign in (-1, 1):
            terms = tuple(
                (k, int(v * d) * sign % d)
                for k, v in comb.items()
                if v.denominator != 1
            )
            key = "g", (d, terms)
            if key in rows:
                continue
            a, b = pack.hr.cg(rows, d, terms)
            gap = b - sum(c * prices[k] for k, c in a.items())
            if gap > 1e-6:
                candidates[key] = (a, b)
    return candidates


class Solver:
    def __init__(self, rows):
        self.lp = lp = _Highs()
        lp.setOptionValue("output_flag", False)
        lp.setOptionValue("solver", "simplex")
        lp.setOptionValue("threads", 1)
        self.idx = idx = {}
        for a, _ in rows.values():
            for i in a:
                idx.setdefault(i, len(idx))
        n = len(idx)
        obj = [int(type(k) is int) for k in idx]
        lp.addCols(n, obj, [0] * n, [lp.getInfinity()] * n, 0, [], [], [])
        self.rows = {}
        self.extend(rows)

    def extend(self, extra):
        starts = []
        col = []
        val = []
        rhs = []
        for k, (a, b) in extra.items():
            if k in self.rows:
                continue
            self.rows[k] = a, b
            rhs.append(float(b))
            starts.append(len(col))
            for i, v in a.items():
                col.append(self.idx[i])
                val.append(float(v))
        if not rhs:
            return
        self.lp.addRows(
            len(rhs),
            rhs,
            [self.lp.getInfinity()] * len(rhs),
            len(col),
            starts,
            col,
            val,
        )
        require(self.lp.getNumRow() == len(self.rows), "row intake")

    def get(self):
        self.lp.run()
        require(
            self.lp.modelStatusToString(self.lp.getModelStatus()) == "Optimal",
            "LP failure",
        )
        info = self.lp.getSolution()
        m = {k: v for k, v in zip(self.rows, info.row_dual, strict=True) if v > 1e-9}
        prices = dict(zip(self.idx, info.col_value, strict=True))
        exact = pack.hs.rational_basis(self.rows, m)
        require(exact is not None, "failed rational support")
        return exact, prices


def run(args, name):
    folder = args.out / name
    folder.mkdir()
    x, rows, native = cliques.load(name, folder)
    code = cliques.codes(native)
    cache = {}

    def restore(k, j):
        if k == "g":
            for t, i, _ in j[1]:
                restore(t, i)
        if k != "q":
            return
        key = k, (tuple(j[0]), tuple(map(tuple, j[1])))
        if key in rows:
            return
        scores = []
        for s, w in j[1]:
            ids = {}
            word = tuple(
                ids.setdefault(code[s - 1][r], 1 << len(ids)) for r in (*j[0], -1)
            )
            if word not in cache:
                cache[word] = cliques.fitch(word)
            scores.append(cache[word].astype("int64") * w)
        rows[key] = dict(j[1]), int(sum(scores).min())

    for file in sorted((args.source / name).glob("round-*.json")):
        obj = json.loads(file.read_bytes())
        for k, j, _, __ in obj["terms"]:
            restore(k, j)
        cliques.union.add_support(x, rows, obj)
    print(name, len(rows), "loaded", flush=True)
    if args.points:
        masks, graph = cliques.graph(native)
        records = json.loads((args.points / f"{name}.json").read_bytes())["points"]
        panel = [{i: v for i, v in point if type(i) is int} for point in records]
        folder2 = "complete" if name == "d1" else "feasible"
        harder = json.loads((args.points / folder2 / f"{name}.json").read_bytes())[
            "points"
        ]
        require(harder, "missing restored-bank witness")
        refined = {i: v for i, v in harder[0] if type(i) is int}
        panel.extend([refined] * len(panel))
    opt = Solver(rows)
    best = None
    for it in range(args.rounds + 1):
        m, prices = opt.get()
        z = pack.hybrid.exact(x.base, {k: (*opt.rows[k], v) for k, v in m.items()})[0]
        obj = pack.proposal(x, opt.rows, m, z)
        print(name, it, len(opt.rows), str(z), float(z), ceil(z), flush=True)
        (folder / f"round-{it}.json").write_bytes(cliques.encode(obj))
        if best is None or z > best:
            chosen = obj
            best = z
        if it == args.rounds:
            break
        if args.points:
            pool = {}
            cliques.separate(
                native, code, masks, graph, prices, panel, pool, 26701 + it, cache
            )
            if it % 3 == 2:
                pool.update(reduce(opt.rows, prices, 699600 + it))
        else:
            pool = reduce(opt.rows, prices, 166600 + it)
        if pool:
            opt.extend(pool)
    pack.publish(args, name, chosen, ceil(best))


def main():
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("source", type=Path)
    cli.add_argument("out", type=Path)
    cli.add_argument("binary", type=Path)
    cli.add_argument("--cases", nargs="+", default=["d3", "d1", "d4"])
    cli.add_argument("--rounds", type=int, default=5)
    cli.add_argument(
        "--points", type=Path, help="Alternate clique and exact tableau passes"
    )
    args = cli.parse_args()
    args.out.mkdir(exist_ok=True, parents=True)
    (args.out / "logs").mkdir(exist_ok=True)
    for name in args.cases:
        run(args, name)


if __name__ == "__main__":
    main()
