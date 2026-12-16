"""Count derivations directly on each distinct admitted native source."""

import argparse
import time
from collections import defaultdict
from functools import cache
from math import prod
from pathlib import Path

from directed_oracle import native
from frontier_actions import digest, require, table
from survive_predict import read_rows


def count(graph):
    choices = defaultdict(lambda: defaultdict(set))
    incoming = set()
    for u, k, v, _ in graph.edges:
        choices[u][k].add(v)
        incoming.add(v)
    (ua,) = set(graph.names) - incoming

    @cache
    def visit(u):
        return prod(sum(visit(v) for v in group) for group in choices[u].values())

    return visit(ua), sum(bool(group) for group in choices.values()), len(graph.edges)


def compute(m, check, watch):
    root = m / "temporal"
    pairs = sorted(
        {
            (d["case"], d["parent"])
            for d in read_rows(root / "decisions.tsv")
            if d["parent"] != "ordinary"
        }
    )
    expected = {(d["case"], d["parent"]): d for d in read_rows(root / "physical.tsv")}
    memo = {}
    rows = []
    t = time.monotonic()
    for case, parent in pairs:
        folder = m / "panel/branches" / case / parent / "early1/run"
        while watch and not (folder / "RESULT.json").exists():
            require(time.monotonic() - t < 1200, "unfinished branch")
            time.sleep(2)
        for i in range(3):
            path = folder / f"grammar-{i:06}/source.pb"
            sig = digest(path)
            if sig not in memo:
                memo[sig] = count(native(path))
            actual = memo[sig]
            want = tuple(
                int(expected[case, parent][f"{key}{i}"])
                for key in ("count", "profiles", "edges")
            )
            rows.append(
                {
                    "case": case,
                    "parent": parent,
                    "stage": i,
                    "source": sig,
                    "count": actual[0],
                    "profiles": actual[1],
                    "edges": actual[2],
                    "match": int(want == actual),
                }
            )
    table(root / "counts.tsv", rows, check)
    print(len(rows), len(memo), sum(r["match"] for r in rows))


if __name__ == "__main__":
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("m", type=Path)
    p.add_argument("--check", action="store_true")
    p.add_argument("--watch", action="store_true")
    a = p.parse_args()
    compute(a.m, a.check, a.watch)
