"""Chronological physical introductions and historical published trajectories."""

import argparse
import time
from collections import defaultdict
from functools import cache
from pathlib import Path

import frontier_trials as ft
import numpy as np
from active_temporal_compact import encode, thresholds
from frontier_actions import digest, read, require, write
from memory_temporal import CLOCKS
from phase_tie_repair import snapshot
from survive_predict import read_rows

OLD = "atg-active.yHXtlBEJ"


class Physical:
    """Rooted clades, Fitch edge events and strict degree-preserving swaps."""

    def __init__(self, x):
        patterns, self.blocks = encode(x)
        length = len(x["reference"])
        self.full = (1 << length) - 1
        self.names = {name: 1 << i for i, name in enumerate(sorted(patterns))}
        tips = {}
        for name, row in patterns.items():
            alt = sum(int(b) << i for i, b in enumerate(row))
            tips[name] = (self.full ^ alt, alt, 0, self.names[name], ())

        @cache
        def visit(t):
            if isinstance(t, str):
                return tips[t]
            ref = alt = ()
            cost = clade = 0
            for v in t:
                a, b, c, k, _ = visit(v)
                ref = thresholds(ref, a)
                alt = thresholds(alt, b)
                cost += c
                clade |= k
            a = b = 0
            layers = []
            for p, q in zip(ref, alt, strict=True):
                a |= p & ~q
                b |= q & ~p
                layers.append(p & q)
                cost += (p & q).bit_count()
            return a, b, cost, clade, tuple(layers)

        self.visit = visit

    def price(self, t):
        _, a, c, _, _ = self.visit(t)
        return a.bit_count() + c

    def state(self, t):
        groups = set()
        layers = [self.visit(t)[1]]

        def visit(node):
            if isinstance(node, str):
                return
            *_, k, x = self.visit(node)
            groups.add(k)
            layers.extend(x)
            for a in node:
                visit(a)

        visit(t)
        require(sum(x.bit_count() for x in layers) == self.price(t), "Fitch layers")
        return groups, np.array(
            [sum((x & k).bit_count() for x in layers) for k in self.blocks]
        )

    def swaps(self, t):
        def replace(v, k, x):
            return (*v[:k], x, *v[k + 1 :])

        def neighbors(v):
            for i, left in enumerate(v):
                if isinstance(left, str):
                    continue
                for j, right in enumerate(v):
                    if i == j:
                        continue
                    for k, u in enumerate(left):
                        inner = replace(left, k, right)
                        yield self.visit(inner)[3], replace(replace(v, i, inner), j, u)
                for split, w in neighbors(left):
                    yield split, replace(v, i, w)

        base = self.price(t)
        out = {}
        for k, v in neighbors(t):
            gain = base - self.price(v)
            if gain > 0:
                out[k] = max(gain, out.get(k, 0))
        return out


def stalk(row):
    x = np.array(
        [
            list(map(int, row[k].split(",")))
            for k in ("block", "deficit", "near", "penalty")
        ],
        dtype=float,
    ).T
    require(
        x.shape == (6, 4) and (x >= 0).all() and (x[:, 2] <= x[:, 1]).all(),
        "incorrect channels",
    )
    return x


def trajectory(g, shape, original, new, strict, move, baseline, paths=0, paid=0):
    splits, blocks = g.state(shape)
    delta = baseline - blocks
    return [
        move,
        int(delta.sum()),
        int(np.abs(delta).sum()),
        len(splits - original),
        len(new & splits) / max(1, len(new)),
        int(bool(splits & strict)),
        paths,
        paid,
    ]


def action(g, initial, shapes, stages):
    prices = [g.price(v) for v in shapes]
    start, base = g.state(initial)
    sets = [g.state(t)[0] for t in shapes]
    new = (sets[1] | sets[2]) - start
    winner = shapes[prices.index(min(prices))]
    strict = g.swaps(winner)
    charts = [int(r["best"]) for r in stages]
    require(
        charts[0] == prices[0]
        and charts[2] <= min(prices)
        and charts == sorted(charts, reverse=True),
        "physical quote",
    )
    raw = [
        prices[0],
        prices[0] - prices[1],
        prices[0] - prices[2],
        charts[0] - charts[1],
        charts[0] - charts[2],
        min(prices) - charts[2],
        len(sets[1] - start),
        len(sets[2] - start),
        len(new),
        len(sets[1] & sets[2] - start),
        len(strict),
        sum(strict.values()),
        max(strict.values(), default=0),
        sum(k.bit_count() for k in strict),
    ]
    for s in stages:
        raw.extend(
            np.log1p(
                [int(s[k]) for k in ("count", "edges", "physical_nodes", "whole_ties")]
            ).tolist()
        )
    st = np.stack([stalk(s) for s in stages])
    for x in st:
        raw.extend(x.sum(0).tolist())
    # Absolute block costs by condition and their changes, in common block order.
    z = trajectory(g, winner, start, new, set(strict), charts[0] - charts[2], base)
    return {
        "before": charts[0],
        "price": charts[2],
        "raw": raw,
        "cells": st.tolist(),
        "new": sorted(new),
        "strict": sorted(strict),
        "z": z,
    }, (start, new, set(strict), base)


def data(u, prior):
    root = u.parent / OLD if prior else u
    cohort = 7719319 if prior else 7719320
    inputs = []

    def rows(name):
        p = root / name
        inputs.append(p)
        return read_rows(p)

    roster = rows("policy/roster.tsv" if prior else "panel/roster.tsv")
    sources = {r["case"]: Path(r["snapshot"]) / "witness.pb" for r in roster}
    offers = {
        (r["case"], r["parent"]): r
        for r in rows("temporal/fresh/parents.tsv" if prior else "policy/offers.tsv")
    }
    stages = defaultdict(list)
    for r in rows("temporal/fresh-stages.tsv" if prior else "policy/stages.tsv"):
        stages[r["case"], r["parent"]].append(r)
    if prior:
        fore = {
            (r["case"], r["parent"], r["schedule"]): r
            for r in rows("panel/history.tsv")
        }
        jobs = defaultdict(list)
        for r in rows("panel/jobs.tsv"):
            jobs[r["case"], r["parent"], r["schedule"], int(r["pair"])].append(
                r["kind"]
            )
        require(len(stages) == 125, "historical coverage")
    else:
        require(set(stages) == set(offers), "fresh options")
    out = {}
    for c, f in sorted(sources.items()):
        g = Physical(ft.data(f"literal-{cohort}/{c}"))
        inputs.append(f)
        initial, _, price = snapshot(f)
        require(g.price(initial) == price, "initial score")
        options = {}
        for key in sorted(k for k in stages if k[0] == c):
            _, p = key
            offer = offers[key]
            shapes = [initial]
            for tag in ("neutral", "child"):
                q = Path(offer[tag])
                inputs.append(q)
                require(digest(q) == offer[tag + "_sha"], "donor changed")
                shape, _, score = snapshot(q)
                require(score == g.price(shape), "donor score")
                shapes.append(shape)
            chain = sorted(stages[key], key=lambda z: int(z["stage"]))
            require([int(r["stage"]) for r in chain] == [0, 1, 2], "physical stages")
            item, (start, new, strict, baseline) = action(g, initial, shapes, chain)
            item["origin"] = offer.get("method", p)
            if prior:
                traces = {}
                for s in CLOCKS:
                    sample = fore[c, p, s]
                    ordinary = fore[c, "ordinary", s]
                    require(int(sample["arrival"]) == item["price"], "training arrival")
                    z = [item["z"]]
                    for i in range(1, 5):
                        q = (
                            root
                            / "panel/branches"
                            / c
                            / p
                            / s
                            / "run"
                            / f"search-{i - 1:06}"
                            / "witness.pb"
                        )
                        inputs.append(q)
                        tree, _, score = snapshot(q)
                        require(
                            score == int(sample[f"search{i}"]) == g.price(tree),
                            "training witness",
                        )
                        kinds = jobs[c, p, s, i]
                        require(len(kinds) == 2, "job coverage")
                        z.append(
                            trajectory(
                                g,
                                tree,
                                start,
                                new,
                                strict,
                                price - score,
                                baseline,
                                kinds.count("paths"),
                                kinds.count("paid"),
                            )
                        )
                    a = np.array(z)
                    gain = int(ordinary["score"]) - int(sample["score"])
                    y = [
                        gain,
                        int(gain > 0),
                        z[-1][4],
                        int(bool(a[:, 6].sum())),
                        int(bool(a[:, 7].sum())),
                        int(bool(a[1:, 5].sum())),
                        int(sample["work"]) / 1e6,
                        price - int(ordinary["score"]),
                    ]
                    traces[s] = {"history": z, "target": y}
                item["labels"] = traces
            options[p] = item
        out[c] = {"before": price, "offers": options}
    return out, inputs


def prepare(u, prior, check):
    tic = time.process_time()
    root = u / "time"
    label = "prior" if prior else "fresh"
    out, files = data(u, prior)
    target = root / f"{label}.json"
    manifest = root / f"{label}-inputs.json"
    files.extend(
        [
            Path(__file__).resolve(),
            *[
                Path(__file__).with_name(k + ".py").resolve()
                for k in (
                    "active_temporal_compact",
                    "phase_tie_repair",
                    "frontier_trials",
                    "memory_temporal",
                )
            ],
        ]
    )
    pins = {str(p): digest(p) for p in set(files)}
    if check:
        require(out == read(target) and pins == read(manifest), "changed feature input")
    else:
        write(target, out)
        write(manifest, pins)
        write(root / f"{label}-cost.json", {"cpu_s": time.process_time() - tic})
    print(label, len(out), len(files), time.process_time() - tic, flush=True)


if __name__ == "__main__":
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument("u", type=Path)
    ap.add_argument("--prior", action="store_true")
    ap.add_argument("--check", action="store_true")
    args = ap.parse_args()
    prepare(args.u.resolve(), args.prior, args.check)
