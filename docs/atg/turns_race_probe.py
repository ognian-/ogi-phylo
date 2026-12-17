"""Small exact coherent-swap probe. Reads opening states only."""

import argparse
from dataclasses import dataclass
from itertools import combinations
from pathlib import Path
from time import process_time

import frontier_trials as ft
import numpy as np
from foundry_time_data import Physical
from frontier_actions import digest, require, table, write
from phase_tie_repair import snapshot
from preserve_race_lock import seal
from reach_panel_runs import pin
from survive_predict import read_rows
from turns_race_model import SEED

NEUTRAL_LIMIT = 8


@dataclass(frozen=True)
class Swap:
    path: tuple
    inner: int
    sibling: int
    grandchild: int

    @property
    def contacts(self):
        return {self.path, self.path + (self.inner,)}


def candidates(tree, path=()):
    if isinstance(tree, str):
        return
    for i, inner in enumerate(tree):
        if isinstance(inner, str):
            continue
        for j in range(len(tree)):
            if j != i:
                for k in range(len(inner)):
                    yield Swap(path, i, j, k)
        yield from candidates(inner, path + (i,))


def simultaneous(tree, swaps):
    """Descendants before ancestors. Disjoint central edge endpoints preserve each moved clade."""
    plan = {s.path: s for s in swaps}
    require(
        len(set().union(*(s.contacts for s in swaps))) == 2 * len(swaps),
        "overlapping edges",
    )

    def visit(t, path):
        if isinstance(t, str):
            return t
        children = [visit(u, path + (j,)) for j, u in enumerate(t)]
        if path in plan:
            s = plan[path]
            branch = list(children[s.inner])
            branch[s.grandchild], children[s.sibling] = (
                children[s.sibling],
                branch[s.grandchild],
            )
            children[s.inner] = tuple(branch)
        return tuple(children)

    return visit(tree, ())


def vector(g, t):
    n = g.full.bit_length()
    layers = [g.visit(t)[1]]

    def collect(v):
        if isinstance(v, str):
            return
        layers.extend(g.visit(v)[4])
        for child in v:
            collect(child)

    collect(t)
    raw = b"".join(v.to_bytes((n + 7) // 8, "little") for v in layers)
    masks = np.frombuffer(raw, dtype=np.uint8).reshape(len(layers), -1)
    out = np.unpackbits(masks, axis=1, bitorder="little")[:, :n].sum(
        axis=0, dtype=np.int64
    )
    require(out.sum() == g.price(t), "site-price mismatch")
    return out


def dimension(values):
    """Participation ratio of row-normalized Gram. Empty responses have zero support."""
    data = np.asarray(values, dtype=float)
    if not len(data):
        return 0.0
    gram = data @ data.T
    normal = np.sqrt(np.maximum(1, np.diag(gram)))
    gram = gram / normal[:, None] / normal[None, :]
    energy = (gram**2).sum()
    return float(gram.trace() ** 2 / energy) if energy else 0.0


def probe(g, t):
    cost = g.price(t)
    old = g.state(t)[0]
    options = {}
    for s in candidates(t):
        single = simultaneous(t, [s])
        gain = cost - g.price(single)
        if gain < 0:
            continue
        node = single
        for edge in s.path + (s.inner,):
            node = node[edge]
        clade = g.visit(node)[3]
        require(clade not in old, "duplicate clade")
        previous = options.get(clade)
        if previous is None or gain > previous[0]:
            options[clade] = (gain, s, single)
    strict = {k: v[0] for k, v in options.items() if v[0] > 0}
    require(strict == g.swaps(t), "wrong strict support")
    support = sorted(strict) if strict else sorted(options)[:NEUTRAL_LIMIT]
    require(len(support) <= 12, "safety ceiling")
    events = [options[k] for k in support]
    signed = []
    start = vector(g, t)
    for gain, _, target in events:
        response = start - vector(g, target)
        require(response.sum() == gain, "wrong change")
        signed.append(response)
    width = additive = best = positive = negative = 0
    sets = []
    for size in range(1, len(events) + 1):
        for subset in combinations(range(len(events)), size):
            moves = [events[i][1] for i in subset]
            if len(set().union(*(s.contacts for s in moves))) < 2 * size:
                continue
            realized = simultaneous(t, moves)
            new = g.state(realized)[0] - old
            require(new == {support[i] for i in subset}, "lost simultaneous insertion")
            actual = cost - g.price(realized)
            sum_gain = sum(events[i][0] for i in subset)
            width = max(width, size)
            best = max(best, actual)
            additive = max(additive, sum_gain)
            positive = max(positive, actual - sum_gain)
            negative = max(negative, sum_gain - actual)
            sets.append([int(i in subset) for i in range(len(events))])
    return {
        "strict": len(strict),
        "strict_keys": ",".join(map(str, sorted(strict))),
        "neutral": len(options) - len(strict),
        "support": len(support),
        "width": width,
        "offered": sum(strict.values()),
        "peak": max(strict.values(), default=0),
        "feasible": len(sets),
        "additive": additive,
        "joint": best,
        "positive": positive,
        "negative": negative,
        "site_rank": round(dimension(signed), 9),
        "compat_rank": round(dimension(np.asarray(sets).T), 9),
    }


def run(w, check):
    root = w / "race"
    pin(root / "lock.json")
    files = [root / "lock.json", root / "probes-plan.json", Path(__file__).resolve()]
    observed = {(r["case"], r["arm"]): r for r in read_rows(root / "features.tsv")}
    cases = {}
    rows = []
    tic = process_time()
    for r in read_rows(w / "panel/prefix.tsv"):
        c, a = r["case"], r["arm"]
        if (c, a) not in observed:
            continue
        if c not in cases:
            cases = {c: Physical(ft.data(f"literal-{SEED}/{c}"))}
        g = cases[c]
        path = Path(r["witness"])
        t, _, cost = snapshot(path)
        require(
            g.price(t) == cost == int(r["score"]) and digest(path) == r["literal"],
            "bad witness",
        )
        item = probe(g, t)
        require(item["strict"] == int(observed[c, a]["strict"]), "different count")
        rows.append({"case": c, "arm": a, **item})
    path = root / "probes.tsv"
    table(path, rows, check=check or path.exists())
    timing = root / "probes-cost.json"
    if not check and not timing.exists():
        write(timing, {"cases": len(rows), "cpu_s": process_time() - tic})
    seal(root, [*files, path, timing], "probe", check)


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("w", type=Path)
    cli.add_argument("--check", action="store_true")
    args = cli.parse_args()
    run(args.w.resolve(), args.check)
