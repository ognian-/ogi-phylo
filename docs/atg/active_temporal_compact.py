"""Exact compensation channels on physical slots, including a one-point slack."""

import argparse
import time
from collections import Counter, defaultdict
from dataclasses import dataclass
from functools import cache
from pathlib import Path
from types import SimpleNamespace

import frontier_trials as ft
from active_temporal_profiles import OLD
from directed_oracle import native
from frontier_actions import digest, require, table
from memory_temporal import CLOCKS
from survive_predict import read_rows


@dataclass(frozen=True)
class Value:
    count: int
    best: int
    ties: int
    block: tuple
    cost_at_block: tuple
    block_at_best: tuple
    near: tuple


def constant(cost, blocks):
    return Value(1, cost, 1, blocks, (cost,) * len(blocks), blocks, blocks)


def combine(a, b):
    """Cartesian product before applying the common parent transition."""
    return Value(
        a.count * b.count,
        a.best + b.best,
        a.ties * b.ties,
        tuple(x + y for x, y in zip(a.block, b.block, strict=True)),
        tuple(x + y for x, y in zip(a.cost_at_block, b.cost_at_block, strict=True)),
        tuple(x + y for x, y in zip(a.block_at_best, b.block_at_best, strict=True)),
        tuple(
            min(x + v, u + y)
            for x, y, u, v in zip(
                a.near, b.near, a.block_at_best, b.block_at_best, strict=True
            )
        ),
    )


def alternative(a, b):
    """Fold two alternatives with the same boundary signature."""
    if a.best > b.best:
        a, b = b, a
    tie = a.best == b.best
    choices = [
        min((x, u), (y, v))
        for x, y, u, v in zip(
            a.block, b.block, a.cost_at_block, b.cost_at_block, strict=True
        )
    ]
    extra = b.near if tie else b.block_at_best
    return Value(
        a.count + b.count,
        a.best,
        a.ties + b.ties * tie,
        tuple(k[0] for k in choices),
        tuple(k[1] for k in choices),
        tuple(map(min, a.block_at_best, b.block_at_best)) if tie else a.block_at_best,
        tuple(map(min, a.near, extra)) if b.best - a.best <= 1 else a.near,
    )


def insert(store, key, value):
    store[key] = alternative(store[key], value) if key in store else value


def thresholds(counts, mask):
    """Element k marks columns where at least k+1 children demand this state."""
    out = list(counts)
    for i, prior in enumerate(counts):
        out[i] |= mask
        mask &= prior
    out.append(mask)
    return tuple(out)


def minimize(source, patterns, blocks):
    """Physical edge slots define alternatives. Stored node genomes never fix states."""
    full = (1 << len(next(iter(patterns.values())))) - 1
    zero = constant(0, (0,) * len(blocks))
    slots = defaultdict(lambda: defaultdict(set))
    incoming = set()
    for u, k, v, _ in source.edges:
        slots[u][k].add(v)
        incoming.add(v)
    (ua,) = set(source.names) - incoming
    counters = Counter()

    @cache
    def transition(levels):
        return constant(
            sum(k.bit_count() for k in levels),
            tuple(sum((k & m).bit_count() for k in levels) for m in blocks),
        )

    @cache
    def visit(u):
        counters["nodes"] += 1
        if not slots[u]:
            bits = patterns[source.names[u].decode()]
            a = sum(1 << j for j, x in enumerate(bits) if x)
            return {(full ^ a, a): zero}
        states = {((), ()): zero}
        for options in slots[u].values():
            choices = {}
            for v in options:
                for sig, r in visit(v).items():
                    insert(choices, sig, r)
            next_states = {}
            for (p, q), value in states.items():
                for (ref, alt), child in choices.items():
                    key = thresholds(p, ref), thresholds(q, alt)
                    insert(next_states, key, combine(value, child))
                    counters["products"] += 1
            states = next_states
            counters["peak"] = max(counters["peak"], len(states))
        out = {}
        for (p, q), value in states.items():
            ref = alt = 0
            if u == ua:
                require(len(q) == 1, "fixed reference slot")
                levels = q
            else:
                levels = tuple(x & y for x, y in zip(p, q, strict=True))
                for x, y in zip(p, q, strict=True):
                    ref |= x & ~y
                    alt |= y & ~x
            insert(out, (ref, alt), combine(value, transition(levels)))
        return out

    return visit(ua)[0, 0], dict(counters)


def encode(x):
    for column in zip(x["reference"], *x["leaves"].values(), strict=True):
        bases = set(column)
        require(len(bases) <= 2 and bases <= set("ACGT"), "biallelic columns only")
    tips = {
        label: tuple(a != b for a, b in zip(s, x["reference"], strict=True))
        for label, s in x["leaves"].items()
    }
    keys = list(zip(*tips.values(), strict=True))
    chosen = [keys.index(k) for k, _ in Counter(keys).most_common(18)]
    require(len(chosen) == 18, "six triples")
    return tips, tuple(sum(1 << j for j in chosen[i : i + 3]) for i in range(0, 18, 3))


def validate(value, expected):
    require(
        value.count == int(expected["count"])
        and value.ties == int(expected["whole_ties"])
        and value.best == int(expected["best"]),
        "whole prices",
    )
    for key, number in [
        ("block", value.block),
        ("penalty", tuple(k - value.best for k in value.cost_at_block)),
        (
            "deficit",
            tuple(x - y for x, y in zip(value.block_at_best, value.block, strict=True)),
        ),
        ("near", tuple(x - y for x, y in zip(value.near, value.block, strict=True))),
    ]:
        require(
            number == tuple(map(int, expected[key].split(","))),
            (expected["case"], expected["parent"], key, number, expected[key]),
        )


def verify(u, prior, check, wait):
    label = "prior" if prior else "fresh"
    cohort = u.parent / OLD if prior else u
    t = time.monotonic()
    memo = {}
    rows = []
    for r in read_rows(u / "temporal" / f"{label}-stages.tsv"):
        case, k, i = r["case"], r["parent"], int(r["stage"])
        branch = cohort / "panel/branches" / case / k
        paths = [branch / s / "run" / f"grammar-{i:06}" / "source.pb" for s in CLOCKS]
        while wait and not all(
            (p.parent.parent / "RESULT.json").exists() for p in paths
        ):
            require(time.monotonic() - t < 1500, "missing paid run")
            time.sleep(2)
        (sha,) = set(map(digest, paths))
        if sha not in memo:
            tips, blocks = encode(ft.data(f"literal-{7719319 - prior}/{case}"))
            graph = native(paths[0])
            require(len(graph.edges) == int(r["edges"]), "physical edges")
            memo[sha] = minimize(graph, tips, blocks)
        value, stats = memo[sha]
        validate(value, r)
        rows.append(
            {
                "case": case,
                "parent": k,
                "stage": i,
                "source": sha,
                "count": value.count,
                **stats,
            }
        )
    table(u / "temporal" / f"{label}-compact.tsv", rows, check)
    print(
        label,
        len(rows),
        len(memo),
        max(r["peak"] for r in rows),
        max(r["count"] for r in rows),
        flush=True,
    )


def stress(m):
    """Two competing pairings per quartet, all with the same outgoing signature."""
    slots = []
    names = {0: b"", 1: b""}
    tips = {}

    def add(u, k, v):
        slots.append((u, k, v, []))

    add(0, 0, 1)
    for j in range(m):
        start = j * 10 + 2
        for i, k in enumerate(range(start, start + 10)):
            label = str(k)
            names[k] = label.encode() if i < 4 else b""
            if i < 4:
                tips[label] = (i // 2, i % 2, i // 2)
        for t, order in enumerate(((0, 1, 2, 3), (0, 2, 1, 3))):
            a = start + 4 + 3 * t
            add(1, j, a)
            for h in range(2):
                v = a + h + 1
                add(a, h, v)
                for side in range(2):
                    add(v, side, start + order[2 * h + side])
    graph = SimpleNamespace(edges=slots, names=names)
    return minimize(graph, tips, (1, 2, 4, 7))


if __name__ == "__main__":
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("u", type=Path)
    p.add_argument("--check", action="store_true")
    p.add_argument("--watch", action="store_true")
    args = p.parse_args()
    print(stress(40), flush=True)
    for discovery in (True, False):
        verify(args.u, discovery, args.check, args.watch)
