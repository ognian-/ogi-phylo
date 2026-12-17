"""Reconstruct the physical moves by edge surgery and independently price exported trees."""

import argparse
import gc
import json
from functools import cache
from pathlib import Path

import numpy as np
from cursors_signal_attach import serial
from cursors_signal_native import encode
from stitches_signal import BANK, TAKE, digest, require, sets, table


def initial(g):
    ua = 2 * g.n - 1
    joins = list(map(int, serial(g, g.witness).split()))
    graph = [set() for _ in range(ua + 1)]
    for i, leaf in enumerate(joins):
        x = g.n + i // 2
        graph[x].add(leaf)
        graph[leaf].add(x)
    graph[ua].add(ua - 1)
    graph[ua - 1].add(ua)
    return tuple(tuple(sorted(row)) for row in graph)


def surgery(graph, row):
    u, v = row["u"], row["v"]
    require(v in graph[u], "cut no longer present")
    out = list(graph)

    def replace(root, opposite, x, y):
        if x < 0:
            require(y < 0, "missing landing")
            return
        a, b = [w for w in out[root] if w != opposite]
        require(
            y in graph[x] and root not in (x, y) and opposite not in (x, y),
            "missing edge",
        )
        for s, t in [(root, a), (root, b), (x, y)]:
            out[s] = tuple(e for e in out[s] if e != t)
            out[t] = tuple(e for e in out[t] if e != s)
        for s, t in [(a, b), (root, x), (root, y)]:
            out[s] = (*out[s], t)
            out[t] = (*out[t], s)

    replace(u, v, row["l"], row["a"])
    replace(v, u, row["r"], row["b"])
    return tuple(out)


def physical(g, graph):
    def visit(x, parent):
        if x < g.n:
            require(graph[x] == (parent,), "dangling tip")
            return x
        l, r = [w for w in graph[x] if w != parent]
        return g.combine(visit(l, x), visit(r, x))

    return visit(graph[-1][0], len(graph) - 1)


def exported(g, values):
    index = list(range(g.n))
    for a, b in zip(values[::2], values[1::2], strict=True):
        index.append(g.combine(index[a], index[b]))
    require(
        len(index) == 2 * g.n - 1 and g.tax[index[-1]] == (1 << g.n) - 1, "missing taxa"
    )
    return index[-1]


def counter(g):
    length = len(g.active)
    null = np.zeros(length, dtype=np.int16)

    def clash(x, y):
        hits = (x[0] & y[0]) | (x[1] & y[1]) | (x[2] & y[2]) | (x[3] & y[3])
        v = g.full ^ hits
        if not v:
            return null
        return np.unpackbits(
            np.frombuffer(v.to_bytes((length + 7) // 8, "little"), dtype=np.uint8),
            bitorder="little",
            count=length,
        )

    @cache
    def inner(t):
        if t < g.n:
            return null
        a, b = g.children[t]
        return inner(a) + inner(b) + clash(g.msg(a), g.msg(b))

    def vector(t):
        return inner(t) + clash(g.ref, g.msg(t))

    return vector


def disagreement(diff, index):
    return ",".join(f"{index[i]}={int(diff[i]):+d}" for i in np.flatnonzero(diff))


def verify(root, path, check):
    stats = json.loads((path / "stats.json").read_text())
    require(
        stats["trace"] == digest(path / "trace")
        and stats["input"] == digest(path / "input"),
        "trace changed",
    )
    g, base, goals, source = sets(root, stats["name"])
    require(stats["targets"] == digest(source), "changed panel")
    idx = np.array(list(g.active)) + 1
    lower = goals.min(0)
    upper = goals.max(0)
    decrease = base > upper
    increase = base < lower
    vector = counter(g)
    require(np.array_equal(vector(g.witness), base), "wrong per-site prices")
    trees = {-1: g.witness}
    seen = {g.witness}
    diagrams = {-1: initial(g)}
    labels = {}
    paths = []
    frontier = []
    running = np.maximum(base - goals, 0).sum(1)
    response = running.copy()
    best_equal = running.copy()
    depth = 0
    for line in (path / "trace").read_text().splitlines():
        fields = line.split()
        kind = fields[0]
        if kind == "take":
            row = dict(zip(TAKE, map(int, fields[1:]), strict=True))
            d = row["depth"]
            if d != depth:
                if d >= 3:
                    diagrams = {
                        k: v for k, v in diagrams.items() if paths[k]["depth"] == d - 1
                    }
                depth = d
                labels = {}
            ident = row["id"]
            require(
                ident == len(paths)
                and (d == 1 or paths[row["parent"]]["depth"] == d - 1),
                "broken chain",
            )
        elif kind == "tree":
            i, p, *joins = map(int, fields[1:])
            graph = surgery(diagrams[row["parent"]], row)
            t = physical(g, graph)
            require(
                t == exported(g, joins) and i == ident and t not in seen,
                "different topology",
            )
            seen.add(t)
            c = vector(t)
            hard = (
                np.maximum(c - upper, 0) * decrease
                + np.maximum(lower - c, 0) * increase
            )
            residual = np.maximum(c - goals, 0).sum(1)
            key = tuple(c.tolist())
            require(
                int(c.sum()) == g.score(t) == p == row["price"] <= stats["cap"],
                "wrong price",
            )
            require(
                residual.min() == row["E"]
                and hard.sum() == row["hard"]
                and (c[decrease] > upper[decrease]).sum() == row["missing"],
                "wrong gap",
            )
            if key not in labels:
                labels[key] = [row["label"], 0]
            labels[key][1] += 1
            require(labels[key] == [row["label"], row["copy"]], "class")
            diagrams[ident] = graph
            trees[ident] = t
            running = np.minimum(running, residual)
            if p == 629:
                best_equal = np.minimum(best_equal, residual)
            near = int(np.argmin(residual))
            delta = c - base
            paths.append(
                {
                    **row,
                    "target": near,
                    "delta": disagreement(delta, idx),
                    "above": disagreement(np.maximum(c - goals[near], 0), idx),
                    "below": disagreement(np.minimum(c - goals[near], 0), idx),
                    "clades": g.value(t),
                }
            )
        elif kind == "bank":
            bank = dict(zip(BANK, map(int, fields[1:]), strict=True))
            require(
                bank["unique"] == len(seen) and bank["labels_taken"] == len(labels),
                "frontier",
            )
            frontier.append(bank)
        else:
            require(kind == "hits", "unknown output")
            now = np.array(list(map(int, fields[2:])))
            require(
                np.all(now <= running) and (d == 1 or np.all(now <= response)),
                "coverage",
            )
            response = now

    def key(r):
        return (r["E"], r["price"], r["depth"], r["id"])

    choice = {
        "pay": min(paths, key=lambda r: (r["price"], *key(r))),
        "target": min(paths, key=key),
        "repair": min(paths, key=lambda r: (r["missing"], r["hard"], *key(r))),
    }
    result = []
    for label, r in choice.items():
        dest = path / (label + ".pb")
        p, ua = encode(g, trees[r["id"]], dest, check or dest.exists())
        require(r["price"] == p, "traceback")
        result.append(
            {"kind": label, **r, "ua": ua, "sha256": digest(dest), "path": str(dest)}
        )
        if p < 629:
            print("RECORD", p, dest, flush=True)
    for name, data in [("verified", paths), ("choices", result), ("summary", frontier)]:
        out = path / (name + ".tsv")
        table(out, data, check=check or out.exists())
    progress = [
        {
            "target": i,
            "start": v,
            "reachable": response[i],
            "retained": running[i],
            "at629": best_equal[i],
        }
        for i, v in enumerate(np.maximum(base - goals, 0).sum(1))
    ]
    table(
        path / "response.tsv", progress, check=check or (path / "response.tsv").exists()
    )
    print(
        path.parent.name,
        path.name,
        len(paths),
        [(k, r["price"], r["E"], r["hard"], r["missing"]) for k, r in choice.items()],
        round(running.mean(), 3),
        round(best_equal.mean(), 3),
        flush=True,
    )


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("archive", type=Path)
    cli.add_argument("cohort")
    cli.add_argument("--pattern", default="*")
    cli.add_argument("--check", action="store_true")
    a = cli.parse_args()
    root = a.archive.resolve()
    for c in a.cohort.split(","):
        for f in sorted((root / "signal" / c).glob(a.pattern)):
            if (f / "stats.json").is_file():
                verify(root, f, a.check)
                gc.collect()
