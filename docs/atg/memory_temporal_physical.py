"""Diagnostic exact physical-merge overlay and incremental coherent cost cache."""

import argparse
import time
from collections import defaultdict
from functools import cache
from math import log2, prod
from pathlib import Path

import frontier_trials as ft
import numpy as np
from directed_oracle import native
from frontier_actions import digest, require, table
from memory_temporal import OLD
from memory_temporal_profiles import Blocks
from survive_predict import read_rows


def rights(g, tips):
    """Use genomes for node identity only. All internal states are free in cost()."""
    out = defaultdict(list)
    incoming = set()
    for u, k, v, changes in g.edges:
        out[u].append((k, v, changes))
        incoming.add(v)
    (ua,) = set(g.names) - incoming
    genomes = {ua: g.reference}
    todo = [ua]
    while todo:
        u = todo.pop()
        for _, v, changes in out[u]:
            current = bytearray(genomes[u])
            for i, base in changes:
                current[i - 1] = b"ACGT"[base.bit_length() - 1]
            value = bytes(current)
            if v in genomes:
                require(genomes[v] == value, "inconsistent label")
            else:
                genomes[v] = value
                todo.append(v)

    @cache
    def bits(u):
        if not out[u]:
            return tips[g.names[u].decode()]
        return sum({bits(v) for _, v, _ in out[u]})

    @cache
    def key(u):
        if u == ua:
            return None
        if not out[u]:
            return bits(u)
        return (genomes[u], tuple(sorted({bits(v) for _, v, _ in out[u]})))

    return {(key(u), bits(v), key(v)) for u, _, v, _ in g.edges}


class Chart:
    """Persistent edge map, recomputing affected messages only."""

    def __init__(self, h, edges, previous=None):
        self.h = h
        self.previous = previous
        self.edges = edges if previous is None else edges | previous.edges
        self.slots = defaultdict(lambda: defaultdict(set))
        parents = defaultdict(set)
        for u, k, v in self.edges:
            self.slots[u][k].add(v)
            parents[v].add(u)
        self.changed = {
            u for u, k, v in (edges if previous is None else edges - previous.edges)
        }
        todo = list(self.changed)
        while todo:
            for p in parents[todo.pop()]:
                if p not in self.changed:
                    self.changed.add(p)
                    todo.append(p)
        self.memo = {}
        self.evals = 0
        self.values, self.derivations = self.cost(None)
        self.joint = self.values[: h.width]
        self.single = self.values[h.width :].reshape(h.width, 3).sum(1)
        require((self.joint >= self.single).all(), "coherent response")
        if previous is not None:
            require(
                self.derivations >= previous.derivations
                and (self.values <= previous.values).all(),
                "non-monotone extension",
            )

    def cost(self, u):
        if isinstance(u, int):
            return self.h.leaves[u], 1
        if u not in self.memo:
            if self.previous is not None and u not in self.changed:
                self.memo[u] = self.previous.cost(u)
            else:
                self.evals += 1
                values = []
                counts = []
                for choices in self.slots[u].values():
                    options, n = zip(*(self.cost(v) for v in choices), strict=True)
                    values.append(np.minimum.reduce(options))
                    counts.append(sum(n))
                state = sum(values)
                msg = (
                    state[:, 0]
                    if u is None
                    else (state[:, :, None] + self.h.dist).min(axis=1)
                )
                self.memo[u] = msg, prod(counts)
        return self.memo[u]


def physical(root, folder, seed):
    roster = {r["case"]: r for r in read_rows(root / "policy/roster.tsv")}
    previous = None
    for r in read_rows(root / "temporal/fresh/parents.tsv"):
        case = r["case"]
        if previous != case:
            x = ft.data(f"literal-{seed}/{case}")
            path = Path(roster[case]["snapshot"]) / "source.pb"
            h = Blocks(x, path)
            base = Chart(h, rights(native(path), h.tips))
            previous = case
        chain = [base]
        for tag in ("neutral", "child"):
            f = Path(r[tag])
            require(digest(f) == r[tag + "_sha"], "changed proposal")
            chain.append(Chart(h, rights(native(f), h.tips), chain[-1]))
        a, b, c = chain
        row = {
            "case": case,
            "parent": r["parent"],
            "rights_neutral": len(b.edges) - len(a.edges),
            "rights_child": len(c.edges) - len(b.edges),
            "joint_neutral": (a.joint - b.joint).sum(),
            "joint_child": (b.joint - c.joint).sum(),
            "single_neutral": (a.single - b.single).sum(),
            "single_child": (b.single - c.single).sum(),
            "changed_blocks": (c.joint < a.joint).sum(),
            "largest_change": (a.joint - c.joint).max(),
            "gap_change": np.abs((a.joint - a.single) - (c.joint - c.single)).sum(),
            "log_growth_neutral": log2(b.derivations) - log2(a.derivations),
            "log_growth_child": log2(c.derivations) - log2(b.derivations),
        }
        for i, z in enumerate(chain):
            row.update(
                {
                    f"gap{i}": (z.joint - z.single).sum(),
                    f"joint{i}": z.joint.sum(),
                    f"single{i}": z.single.sum(),
                    f"blocks{i}": ",".join(map(str, z.joint)),
                    f"count{i}": z.derivations,
                    f"profiles{i}": len(z.slots),
                    f"fresh{i}": z.evals,
                    f"edges{i}": len(z.edges),
                }
            )
        yield row


def verify(m):
    folder = m / "temporal"
    lookup = {(r["case"], r["parent"]): r for r in read_rows(folder / "physical.tsv")}
    checks = read_rows(folder / "admissions.tsv")
    for r in checks:
        k = r["case"], r["parent"]
        z = lookup[k]
        i = r["stage"]
        require(
            z["blocks" + i] == r["physical_blocks"] and z["single" + i] == r["single"],
            ("mismatch", k, i, r["physical_blocks"], z["blocks" + i]),
        )
    print("Verified stages", len(checks))


if __name__ == "__main__":
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("m", type=Path)
    p.add_argument("--check", action="store_true")
    p.add_argument("--verify", action="store_true")
    a = p.parse_args()
    if a.verify:
        verify(a.m)
    else:
        folder = a.m / "temporal"
        for root, seed, name in (
            (a.m, 7719318, "physical"),
            (a.m.parent / OLD, 7719317, "physical-prior"),
        ):
            t = time.process_time()
            out = list(physical(root, folder, seed))
            table(folder / f"{name}.tsv", out, a.check)
            print(name, len(out), time.process_time() - t, flush=True)
