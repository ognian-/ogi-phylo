"""Find the exact label price of opening any subset of matched scaffold vertices."""

import argparse
from concurrent.futures import ProcessPoolExecutor
from pathlib import Path
from time import process_time_ns

import numpy as np

from foundry_policy_common import (
    SEED,
    Blocks,
    Chart,
    Frontier,
    Landscape,
    encode_source,
    ft,
    layout,
    native,
    read_rows,
    require,
    rights,
    rooted,
    scaffold,
    snapshot,
    table,
)
from memory_shared_blocks import save


class Pair:
    """Pair two copies of one fixed scaffold with private terminal subtrees."""

    def __init__(self, x, scheme):
        self.scheme = scheme
        self.stars = [ft.tree(x, 0, k) for k in (0, 255)]
        self.trees = [layout(scheme, star) for star in self.stars]
        self.ids = {}

        def visit(t):
            if isinstance(t, int):
                return
            for c in t:
                visit(c)
            self.ids[t] = len(self.ids)

        visit(scheme)
        self.n = len(self.ids)
        require(self.n == 9, "fixed experiment")
        ref = x["reference"]
        code = np.array(
            [
                [b"ACGT".index(c.encode()) for c in row]
                for row in [ref, *x["leaves"].values()]
            ],
            dtype=np.int16,
        )
        alt = np.where(code != code[0], code, -1).max(axis=0)
        alt = np.where(alt < 0, code[0], alt)
        require(
            ((code == code[0]) | (code == alt)).all(),
            "must be biallelic with reference",
        )
        self.base = np.stack([code[0], alt])
        self.col = np.arange(len(ref))
        self.distance = np.array(
            [[(i ^ j).bit_count() for j in range(4)] for i in range(4)], dtype=np.int16
        )
        self.tip = {}
        for i, k in enumerate(x["leaves"]):
            self.tip[k] = (code[i + 1] != code[0]).astype(np.int16)
        self.rows = {}
        for t in self.trees:
            self.private(t)
        self.free = sum(int(self.private(t)[:, 0].sum()) for t in self.trees)

    def private(self, t):
        if t not in self.rows:
            if isinstance(t, str):
                values = (self.tip[t][:, None] != np.arange(2)).astype(np.int16) * 100
            else:
                values = sum(self.private(c) for c in t)
            self.rows[t] = values
        v = self.rows[t]
        return np.minimum(v, v[:, ::-1] + 1)

    def solve(self, masks, trace=False):
        rows = {}

        def visit(s, a, b):
            if isinstance(s, int):
                x, y = self.private(a), self.private(b)
                return (x[:, :, None] + y[:, None, :]).reshape(1, -1, 4)
            v = sum(visit(k, x, y) for k, x, y in zip(s, a, b, strict=True))
            if len(v) == 1 and len(masks) > 1:
                v = np.repeat(v, len(masks), axis=0)
            forced = (masks >> self.ids[s]) & 1
            v[:, :, 1:3] += 100 * forced[:, None, None].astype(np.int16)
            if trace:
                rows[s] = v[0]
            # Hamming transform along each coordinate of the state pair.
            for axis in (1, 2):
                v = np.minimum(v, v[:, :, np.arange(4) ^ axis] + 1)
            return v

        costs = visit(self.scheme, *self.trees)[:, :, 0].sum(axis=1)
        if not trace:
            return costs
        require(len(masks) == 1, "one trace")
        states = [{}, {}]

        def assign(i, t, state):
            states[i][t] = self.base[state, self.col].tolist()

        def private(i, t, prev):
            values = self.rows[t]
            state = np.where(
                values[self.col, prev] <= values.min(axis=1) + 1,
                prev,
                values.argmin(axis=1),
            )
            assign(i, t, state)
            if not isinstance(t, str):
                for child in t:
                    private(i, child, state)

        def walk(s, a, b, prev):
            if isinstance(s, int):
                private(0, a, prev >> 1)
                private(1, b, prev & 1)
                return
            values = rows[s] + self.distance[prev]
            state = np.where(
                values[self.col, prev] == values.min(axis=1),
                prev,
                values.argmin(axis=1),
            )
            assign(0, a, state >> 1)
            assign(1, b, state & 1)
            for k, x, y in zip(s, a, b, strict=True):
                walk(k, x, y, state)

        walk(self.scheme, *self.trees, np.zeros(len(self.col), dtype=np.int32))
        return int(costs[0]), states

    def support(self, masks):
        """For each orientation vector, record which parental roles can realize it."""

        def visit(t):
            if isinstance(t, int):
                if t >= 8:
                    return np.ones((1, 256), dtype=bool), np.ones((1, 256), dtype=bool)
                bit = ((np.arange(256) >> t) & 1).astype(bool)[None, :]
                return ~bit, bit
            matched = ((masks >> self.ids[t]) & 1).astype(bool)[:, None]
            choices = [visit(c) for c in t]
            all_inputs = (choices[0][0] | choices[0][1]) & (
                choices[1][0] | choices[1][1]
            )
            return tuple(
                np.where(matched, all_inputs, choices[0][i] & choices[1][i])
                for i in (0, 1)
            )

        a, b = visit(self.scheme)
        return a | b


def worker(job):
    archive, row, check = job
    start = process_time_ns()
    case = row["case"]
    folder = archive / "policy/common/subsets" / case
    if not check:
        folder.mkdir(parents=True, exist_ok=True)
    src = Path(row["snapshot"]) / "source.pb"
    _, basis, price = snapshot(src)
    x = ft.data(f"literal-{SEED}/{case}")
    graph = Landscape(x)
    h = Blocks(x, src)
    first = Chart(h, rights(native(src), h.tips))
    scorer = Frontier(x, h)
    template = scaffold(x, graph)
    pair = Pair(x, template)
    costs = np.array(
        [graph.score(layout(template, ft.tree(x, 0, k))) for k in range(256)]
    )
    masks = np.arange(1 << pair.n)
    debt = pair.solve(masks) - pair.free
    allowed = pair.support(masks)
    counts = allowed.sum(axis=1)
    best = np.where(allowed, costs, 100000).min(axis=1)
    require(
        debt[0] == 0 and counts[-1] == 256 and int(costs[0] + costs[-1]) == pair.free,
        "invalid endpoints",
    )
    for bit in range(pair.n):
        more = masks | (1 << bit)
        require(
            np.all(debt[more] >= debt)
            and np.all(counts[more] >= counts)
            and np.all(best[more] <= best),
            "nonmonotone",
        )
    free = masks[debt == 0]
    control = max(free, key=lambda k: (counts[k], int(k).bit_count(), -k))
    qualified = min(free, key=lambda k: (best[k], -counts[k], k))
    cheapest = min(masks[best == costs.min()], key=lambda k: (debt[k], -counts[k], k))
    save(
        folder / "panel.npz",
        {"debt": debt, "allowed": allowed, "best": best, "costs": costs},
        check,
    )
    out = []
    for arm, k in [("broad", control), ("best", qualified), ("least", cheapest)]:
        cost, values = pair.solve(np.array([k]), trace=True)
        require(cost == debt[k] + pair.free, "inconsistent assignment")
        chart = first
        actual = 0
        for i, (state, t) in enumerate(zip(values, pair.trees, strict=True)):
            file = folder / f"{arm}-{i + 1}.pb"
            if not check:
                encode_source(file, x["reference"].encode(), [(t, state)])
            shape, obs, score = snapshot(file)
            require(
                obs == basis and shape == rooted(t), "changed topology or observations"
            )
            actual += score
            chart = Chart(h, rights(native(file), h.tips), chart)
        measure = scorer.evaluate(chart)
        require(
            actual == cost and measure["best"] <= min(price, best[k]), "failed opening"
        )
        if arm != "broad":
            require(measure["best"] == min(price, best[k]), "suboptimal price")
        out.append(
            {
                "case": case,
                "arm": arm,
                "mask": k,
                "debt": debt[k],
                "full_debt": debt[-1],
                "matching_sets": len(free),
                "guaranteed": counts[k],
                "actual": chart.derivations - 1,
                "best": measure["best"],
                "oracle": costs.min(),
                "cheaper_literal": min(costs[0], costs[-1]),
            }
        )
    print(
        case,
        [(r["arm"], r["debt"], r["best"], r["guaranteed"], r["actual"]) for r in out],
        flush=True,
    )
    return out, {"case": case, "process_ns": process_time_ns() - start}


def main(archive, check):
    root = archive / "policy/common/subsets"
    roster = read_rows(archive / "panel/roster.tsv")
    with ProcessPoolExecutor(2) as pool:
        results = list(pool.map(worker, [(archive, row, check) for row in roster]))
    file = root / "counts.tsv"
    table(file, [r for rows, _ in results for r in rows], check=check or file.exists())
    if not check and not (root / "cost.tsv").exists():
        table(root / "cost.tsv", [r for _, r in results])


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("archive", type=Path)
    cli.add_argument("--check", action="store_true")
    args = cli.parse_args()
    main(args.archive.resolve(), args.check)
