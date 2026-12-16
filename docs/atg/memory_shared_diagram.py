"""Contract a rooted physical grammar to a multi-terminal diagram for site responses."""

from functools import lru_cache

import numpy as np

from frontier_actions import require
from memory_shared_blocks import Oracle, prepare


class Diagram:
    def __init__(self, oracle):
        # Keys 1,... are decisions. Nonpositive keys encode negative outcomes.
        self.rank = [-1]
        self.branches = [()]
        self.keys = {}
        self.oracle = oracle
        self.fitch = lru_cache(maxsize=500000)(self.fitch)
        self.fixed = lru_cache(maxsize=500000)(self.fixed)

    def choice(self, slot, branches):
        first = branches[0]
        if len(branches) == 1 or all(b == first for b in branches):
            return first
        key = (slot, branches)
        if key not in self.keys:
            require(len(self.rank) < 10_000_000, "diagram budget")
            self.keys[key] = len(self.rank)
            self.rank.append(slot)
            self.branches.append(branches)
        return self.keys[key]

    def fitch(self, messages):
        if messages[-1] <= 0:
            # At leaves of the diagram, aggregate all child masks at once.
            # Encode the additive cost in high bits and the root mask in low bits.
            if len(messages) == 2:
                x, y = map(int, messages)
                m, n = (-x) & 15, (-y) & 15
                return x + y + m + n - ((m & n) or (16 + (m | n)))
            counts = [sum(bool((-x) & i) for x in messages) for i in (1, 2, 4, 8)]
            best = max(counts)
            cost = sum((-x) >> 4 for x in messages) + len(messages) - best
            return -16 * cost - sum(1 << j for j, x in enumerate(counts) if x == best)
        rank = max(self.rank[x] for x in messages if x > 0)
        child = [
            self.branches[x] if x > 0 and self.rank[x] == rank else None
            for x in messages
        ]
        n = next(len(c) for c in child if c)
        return self.choice(
            rank,
            tuple(
                self.fitch(
                    tuple(
                        sorted(
                            m if c is None else c[j] for m, c in zip(messages, child)
                        )
                    )
                )
                for j in range(n)
            ),
        )

    def fixed(self, mask, msg):
        if msg <= 0:
            return -((-msg) >> 4) - int(not (mask & (-msg)))
        return self.choice(
            self.rank[msg], tuple(self.fixed(mask, x) for x in self.branches[msg])
        )

    def compile(self):
        o = self.oracle
        len(o.active)
        rows = []
        for v in range(o.n):
            if o.tip[v] >= 0:
                rows.append([-(1 << int(b)) for b in o.obs[o.tip[v]]])
                continue
            parts = []
            for j in range(o.node[v], o.node[v + 1]):
                candidates = o.child[o.slot[j] : o.slot[j + 1]]
                if len(candidates) == 1:
                    parts.append(rows[candidates[0]])
                else:
                    parts.append(
                        [self.choice(j, r) for r in zip(*(rows[c] for c in candidates))]
                    )
            if v == o.n - 1:
                return [self.fixed(1 << int(b), x) for b, x in zip(o.obs[0], parts[0])]
            rows.append([self.fitch(tuple(sorted(r))) for r in zip(*parts)])
        raise ValueError("empty grammar")

    def export(self, roots):
        arity = {}
        begin = [0]
        edges = []
        for i, kids in enumerate(self.branches):
            r = self.rank[i]
            require(
                arity.setdefault(r, len(kids)) == len(kids), "misaligned alternatives"
            )
            edges.extend(kids)
            begin.append(len(edges))
        return {
            k: np.array(v, dtype=np.int32)
            for k, v in zip(
                ("rank", "begin", "edge", "roots"), (self.rank, begin, edges, roots)
            )
        }


def price(lib, data, rows):
    import ctypes

    f = ctypes.CDLL(str(lib)).diagram_price
    vec = np.ctypeslib.ndpointer(dtype=np.int32, flags="C_CONTIGUOUS")
    f.argtypes = [
        ctypes.c_int,
        vec,
        vec,
        vec,
        vec,
        ctypes.c_int,
        ctypes.c_int,
        vec,
        np.ctypeslib.ndpointer(dtype=np.uint16, flags="C_CONTIGUOUS"),
    ]
    f.restype = ctypes.c_int
    require(
        rows.ndim == 2
        and 0 < len(rows) < 500_000_000
        and 0 <= rows.min() <= rows.max() < len(data["roots"]),
        "invalid rows",
    )
    rank, begin, edge, roots = (data[key] for key in ("rank", "begin", "edge", "roots"))
    # Check all extents here before forwarding arrays via the research C ABI.
    require(
        all(x.ndim == 1 for x in (rank, begin, edge, roots))
        and 0 < len(rank) <= 10_000_000
        and len(begin) == len(rank) + 1
        and begin[0] == begin[1] == 0
        and begin[-1] == len(edge)
        and np.all(begin[1:] >= begin[:-1])
        and np.all((roots < len(rank)) & (roots >= -65535))
        and np.all(edge >= -(1 << 21)),
        "invalid diagram dimensions",
    )
    sizes = np.diff(begin)
    order = np.argsort(rank)
    require(
        np.all((np.diff(rank[order]) != 0) | (np.diff(sizes[order]) == 0)),
        "misaligned decision widths",
    )
    out = np.empty(len(rows), dtype=np.uint16)
    status = f(
        len(rank),
        rank,
        begin,
        edge,
        roots,
        *rows.shape,
        rows,
        out,
    )
    require(status == 0, ("diagram minimum", status))
    return out


def panel(n, k):
    import itertools
    from math import comb

    if k == 4 and n > 139:
        sites = sorted(
            np.random.default_rng(77341).choice(n, 100, replace=False).tolist()
        )
    else:
        sites = list(range(n))
    count = comb(len(sites), k)
    return np.fromiter(
        itertools.chain.from_iterable(itertools.combinations(sites, k)),
        dtype=np.int32,
        count=count * k,
    ).reshape(count, k)


def run(root, case, check):
    import time
    from pathlib import Path

    from memory_shared_blocks import REACH, digest, native, read_rows, sankoff, save

    start = time.monotonic()
    ref, tips, graphs, active, lo, hi, literal = prepare(root, case)
    folder = root / "shared" / case
    folder.mkdir(exist_ok=True, parents=True)
    save(
        folder / "sites.npz",
        {"active": active, "lo": lo, "hi": hi, "literal": literal},
        check,
    )
    [offer] = [
        r
        for r in read_rows(root.parent / REACH / "policy/dag/main/offers.tsv")
        if r["case"] == case and r["arm"] == "release" and r["admitted"] == "1"
    ]
    donor = Path(offer["file"])
    require(digest(donor) == offer["sha"], "unbound donor")
    value = sankoff(native(donor), ref, tips)
    require(
        int(value.sum()) == int(offer["score"])
        and np.all(lo <= value)
        and np.all(value <= hi),
        "invalid donor",
    )
    save(folder / "donor.npz", {"score": value}, check)
    models = {}
    for arm, graph in graphs.items():
        oracle = Oracle(root / "shared/block.so", graph, ref, tips, active)
        d = Diagram(oracle)
        roots = d.compile()
        data = d.export(roots)
        save(folder / f"{arm}_diagram.npz", data, check)
        models[arm] = data
        print(
            arm,
            "time",
            time.monotonic() - start,
            "nodes",
            len(d.rank),
            "roots",
            len(set(roots)),
            flush=True,
        )
        d.fitch.cache_clear()
        d.fixed.cache_clear()
    lib = root / "shared/diagram.so"
    for k in range(1, 5):
        rows = panel(len(active), k)
        base, release = [price(lib, data, rows) for data in models.values()]
        lower = lo[active][rows].sum(axis=1)
        donor_cost = value[active][rows].sum(axis=1)
        union = np.minimum(base, donor_cost)
        require(np.all(lower <= release) and np.all(release <= union), "nested costs")
        if k == 1:
            require(np.array_equal(base, lower), "wrong singleton")
        print(
            k,
            len(rows),
            "lower",
            np.sum(base > release),
            "merged",
            np.sum(union > release),
            "positive",
            np.sum(base > lower),
            np.sum(release > lower),
            "time",
            time.monotonic() - start,
            flush=True,
        )
        save(folder / f"block{k}.npz", {"base": base, "release": release}, check)


if __name__ == "__main__":
    import argparse
    from pathlib import Path

    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("archive", type=Path)
    parser.add_argument("case", choices=("d3", "d4"))
    parser.add_argument("--check", action="store_true")
    args = parser.parse_args()
    run(args.archive.resolve(), args.case, args.check)
