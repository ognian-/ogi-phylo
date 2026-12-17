"""Count candidate agreement forests on a projection by exact component DP."""

from argparse import ArgumentParser
from collections import defaultdict
from functools import lru_cache
from math import comb
from pathlib import Path
from time import process_time

from repairs_signal import require


def read(path):
    lines = path.read_text().splitlines()
    n, m = map(int, lines[0].split()[:2])
    raw = [tuple(map(int, x)) for x in lines[1 : n + 2]]
    joins = tuple(map(int, lines[n + 2].split()))
    edges = list(zip(joins[::2], joins[1::2], strict=True))
    goals = [tuple(map(int, row.split())) for row in lines[n + 3 :]]
    require(len(edges) == n - 1 and len(raw[0]) == m, "input")
    return raw[1:] + raw[:1], edges, goals


def price(raw, edges):
    n = len(raw) - 1
    state = [tuple(1 << x for x in row) for row in raw[:-1]]
    state.append(tuple(1 << x for x in raw[-1]))
    ref = state.pop()
    p = [0] * len(ref)
    for i, j in [*edges, (2 * n - 2, -1)]:
        a = state[i]
        b = state[j] if j >= 0 else ref
        s = tuple(x & y or x | y for x, y in zip(a, b, strict=True))
        for k, (x, y) in enumerate(zip(a, b, strict=True)):
            p[k] += int(not x & y)
        state.append(s)
    return p


def solve(raw, edges, cost, indices, last=4, witness=False):
    """The pseudo-root has just one cuttable incident edge, leading to the reference."""
    z = (0,) * len(indices)
    archive = []

    @lru_cache(maxsize=80000)
    def combined(a, b):
        if a == z:
            return b, z
        if b == z:
            return a, z
        return (
            tuple(x & y or x | y for x, y in zip(a, b, strict=True)),
            tuple(int(not x & y) for x, y in zip(a, b, strict=True)),
        )

    def zero():
        return [defaultdict(lambda: [0, []]) for _ in range(last + 1)]

    def cut(t, edge):
        for k in reversed(range(last)):
            for (s, c), n in t[k].items():
                entry = t[k + 1][z, c]
                entry[0] += n[0]
                if witness:
                    entry[1].append(([n[0], n[1].copy()] if s == z else n, edge))

    def tip(row, edge):
        t = zero()
        key = tuple(1 << row[j] for j in indices)
        t[0][key, z] = [1, []]
        cut(t, edge)
        return t

    tables = [tip(x, i) for i, x in enumerate(raw[:-1])]
    ref = tip(raw[-1], 2 * len(raw) - 3)
    n = len(raw) - 1
    maximum = 0
    for i, j in [*edges, (2 * n - 2, -1)]:
        x = tables[i]
        y = tables[j] if j >= 0 else ref
        out = zero()
        tables[i] = None
        if j >= 0:
            tables[j] = None
        for k, aa in enumerate(x):
            for h in range(last - k + 1):
                dest = out[k + h]
                for (a, p), m in aa.items():
                    for (b, q), r in y[h].items():
                        s, d = combined(a, b)
                        v = tuple(l + o + u for l, o, u in zip(p, q, d, strict=True))
                        entry = dest[s, v]
                        entry[0] += m[0] * r[0]
                        if witness and k + h:
                            if not k or not h:
                                other = m if k else r
                                if len(other[1]) == 1:
                                    entry[1].extend(other[1])
                                else:
                                    entry[1].append((other, None))
                            else:
                                entry[1].append((m, r))
        if len(tables) < 2 * n - 2:
            cut(out, len(tables))
        maximum = max(maximum, sum(map(len, out)))
        tables.append(out)

    def trace(n):
        if not n[1]:
            yield ()
        for a, b in n[1]:
            for l in trace(a):
                if b is None:
                    yield l
                elif isinstance(b, int):
                    yield (*l, b)
                else:
                    for r in trace(b):
                        yield (*l, *r)

    hist = []
    for k, t in enumerate(out):
        total = sum(x[0] for x in t.values())
        require(total == comb(2 * n - 1, k), "branch multiplicity")
        feasible = 0
        for (_, v), x in t.items():
            if all(a <= cost[j] <= a + k for a, j in zip(v, indices, strict=True)):
                feasible += x[0]
                if witness:
                    archive.extend(trace(x))
        hist.append((k, total, feasible, len(t)))
    if witness:
        require(len(archive) == sum(x[2] for x in hist), "traceback")
    return maximum, hist, archive


if __name__ == "__main__":
    cli = ArgumentParser()
    cli.add_argument("input", type=Path)
    cli.add_argument("--last", type=int, default=4)
    cli.add_argument("--lost", action="store_true")
    cli.add_argument("--cuts", type=Path)
    a = cli.parse_args()
    raw, edges, goals = read(a.input)
    start = price(raw, edges)
    if a.cuts:
        out = a.cuts.open("x")
    for i, target in enumerate(goals):
        now = process_time()
        indices = [
            j
            for j, x in enumerate(start)
            if x > target[j] or (not a.lost and x < target[j])
        ]
        m, h, archive = solve(raw, edges, target, indices, a.last, a.cuts is not None)
        if a.cuts:
            for cuts in archive:
                print(i, len(cuts), *sorted(cuts), file=out)
        print(
            i,
            len(indices),
            m,
            *[x[2] for x in h],
            round(process_time() - now, 3),
            flush=True,
        )
    if a.cuts:
        out.close()
