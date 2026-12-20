#!/usr/bin/env python3
"""Check tight-cover families against exhaustive named trees and all pattern subsets.

Run python3 -B tests/topology_family/covers.py LARCH3 NEW_WORK_DIR.
"""

import json
import random
import runpy
import sys
from collections import Counter
from functools import cache
from itertools import combinations
from pathlib import Path

from optimal import DNA, clades, invoke, literal, trees
from independent_cases import brute


BOUND = runpy.run_path(str(Path(__file__).resolve().parents[1] / "topology_bound/repl.py"))


def partition(column):
    # Include the fixed UA before all named ranks. Relabel states independently
    # at each coordinate, preserving the positions of every observation.
    return tuple(column.index(symbol) for symbol in column)


@cache
def scores(pattern):
    alphabet = {x: 1 << i for i, x in enumerate(sorted(set(pattern)))}
    col = bytes(alphabet[x] for x in pattern)
    return brute(len(pattern) - 1, [col], ())


class Oracle:
    def __init__(self, columns):
        self.columns = columns
        self.n = len(columns[0]) - 1
        self.names = [f"leaf{i}" for i in range(self.n)]
        self.reference = "".join(c[0] for c in columns).encode()
        self.leaves = {name: "".join(c[i] for c in columns).encode()
                       for i, name in enumerate(self.names, 1)}
        patterns = [partition(c) for c in columns]
        weights = Counter(patterns)
        sites = {p: patterns.index(p) + 1 for p in weights}
        costs = {p: scores(p) for p in weights}
        totals = {k: sum(weights[p] * costs[p][k] for p in weights) for k in costs[patterns[0]]}
        self.best = min(totals.values())
        self.winners = {k for k, v in totals.items() if v == self.best}

        # Two patterns conflict exactly when their separate optima have no
        # common named binary tree. No partition-graph algorithm is used here.
        cheap = {}
        self.clades = {}
        for p, site in sites.items():
            floor = len(set(p)) - 1
            cheap[site] = {k for k, v in costs[p].items() if v == floor}
            assert cheap[site]
            if floor == 1 and 2 <= p.count(0) <= self.n - 1:
                self.clades[site] = sum(1 << i for i, x in enumerate(p[1:]) if x)
        edges = [(i, j) for i, j in combinations(cheap, 2) if cheap[i].isdisjoint(cheap[j])]
        self.edges = len(edges)
        self.informative = sum(sum(n > 1 for n in Counter(p).values()) >= 2 for p in weights)
        self.baseline = sum(len(set(p)) - 1 for p in patterns)
        options = {}
        for width in range(len(sites) + 1):
            for subset in combinations(sites.values(), width):
                if all(i in subset or j in subset for i, j in edges):
                    options[frozenset(subset)] = sum(weights[p] for p in sites if sites[p] in subset)
        cover_cost = min(options.values())
        self.tight = self.baseline + cover_cost == self.best
        self.paying = {s: set() for s, w in options.items() if w == cover_cost}
        if self.tight:
            for k in self.winners:
                paid = frozenset(i for i, keys in cheap.items() if k not in keys)
                self.paying[paid].add(k)

    def witness(self, path):
        def named(t):
            return self.names[t] if isinstance(t, int) else tuple(map(named, t))

        tree = named(next(t for t in trees(self.n) if clades(t)[1] in self.winners))
        states, total, _ = BOUND["assign_tree"](tree, self.leaves, self.reference)
        assert total == self.best
        BOUND["encode_source"](path, self.reference, [(tree, states)])

    def validate(self, out, multiset):
        result = json.loads((out / "RESULT.json").read_bytes())
        assert result["complete"] is True and result["minimum_changes"] == self.best, out
        assert result["represented_trees"] == str(len(self.winners)), out
        assert result["global_coverage"] is True and result["mask_order"] == self.names, out
        assert result["multiset_check"] is multiset and result["distinct_floor"] == self.baseline
        assert result["cover_cost"] == self.best - self.baseline and result["conflicts"] == self.edges
        assert result["informative_patterns"] == self.informative
        rows = result["covers"]
        assert len(rows) == len(self.paying), (out, len(rows), self.paying)
        masks = [set() for _ in rows]
        for line in (out / "hierarchy.tsv").read_text().splitlines():
            text, token = line.split("\t")
            index, mask = int(text), int(token, 16)
            assert 0 <= index < len(rows) and mask not in masks[index] and token == f"{mask:x}"
            assert 1 < mask.bit_count() < self.n and mask < 1 << self.n
            masks[index].add(mask)
        seen, covered, families = set(), set(), []
        for row, required in zip(rows, masks):
            paid = frozenset(row["paid_sites"])
            assert len(paid) == len(row["paid_sites"]) and paid not in seen and paid in self.paying, out
            seen.add(paid)
            actual = self.paying[paid]
            initial = {m for site, m in self.clades.items() if site not in paid}
            assert row["initial"] == len(initial)
            assert all(required.issubset(k) for k in actual), (out, row, required)
            if row["status"] == "impossible":
                assert not actual and row["represented_trees"] == "0", (out, row)
                continue
            assert row["status"] in ("resolved", "counted")
            assert ("multiset" in row) == (multiset or row["status"] == "counted")
            assert initial <= required and row["forced_clades"] == len(required), out
            eligible = {k for k in self.winners if required.issubset(k)}
            assert row["represented_trees"] == str(len(eligible)), (out, row, eligible)
            if row["status"] == "resolved":
                # A solved star certifies *every* resolution of that hierarchy.
                assert not any(required.issubset(clades(t)[1]) and clades(t)[1] not in eligible
                               for t in trees(self.n))
            covered.update(eligible)
            families.append(eligible)
        assert covered == self.winners and seen == self.paying.keys(), out
        intersections = sum(bool(set.intersection(*subset)) for k in range(2, len(families) + 1)
                            for subset in combinations(families, k))
        assert result["intersections"] == intersections, out


def cases():
    # The first character in each column is the fixed unary reference.
    yield "two-leaves", ["ACC"]
    yield "constant", ["AAAA"]
    yield "trivial", ["ACCC", "AAAA", "CGCC"]
    yield "pair", ["ACCA", "ACAC"]
    yield "weighted", ["ACCA", "CTTC", "ACAC"]
    yield "weighted-tie", ["ACCA", "CTTC", "ACAC", "CGCG"]
    yield "triangle", ["ACCA", "ACAC", "AACC"]
    yield "components", ["ACCAAAA", "ACACAAA", "AAAACCA", "AAAACAC"]
    # Two independent triangles give nine disjoint covers. Only overlapping
    # families need the bounded inclusion-exclusion path.
    yield "nine", ["ACCAAAA", "ACACAAA", "AACCAAA", "AAAACCA", "AAAACAC", "AAAAACC"]
    # Three minimum covers, but only two can be realized by optimal trees.
    yield "impossible", ["ACACCA", "AACACA", "AAACCC", "AACACC", "AAACCA"]
    # One cover fails its quota. The survivor needs a further forced clade.
    rows = ("AAAAA", "GAACC", "CCCAG", "GAACG", "ACCCC")
    yield "quota", ["".join(col) for col in zip(*rows)]
    yield "ternary", ["AACCG", "ACACG"]
    yield "ternary-copies", ["AACCG", "ACACG", "TTGGA", "GTGTC"]
    # All three pairs intersect, as does the full triple. Each hierarchy
    # alone admits all 15 optimal trees, so pairwise subtraction is insufficient.
    yield "triple", ["AACCG", "ACACG", "ACCAG"]
    rng = random.Random(14519)
    for i in range(25):
        n = 3 + i % 3
        columns = []
        for _ in range(rng.randint(2, 6)):
            bases = DNA[:2 + (i % 7 == 0)]
            column = "".join(rng.choices(bases, k=n + 1))
            columns.extend([column] * rng.choice((1, 1, 2)))
        yield f"random-{i}", columns


def run(tool, root, name, columns):
    oracle = Oracle(columns)
    source = root / f"{name}.pb"
    oracle.witness(source)
    for suffix, options in (("", []), ("-multiset", ["--multiset"])):
        out = root / (name + suffix)
        args = ["--source", source, "--tight-covers", *options]
        invoke(tool, "optimal-topologies", *args, "--out", out, reject=not oracle.tight)
        if not oracle.tight:
            assert not (out / "RESULT.json").exists(), out
            continue
        oracle.validate(out, bool(options))
        invoke(tool, "verify-topologies", *args, "--result", out)
    return len(oracle.paying) if oracle.tight else 0


def queries(tool, root):
    oracle = Oracle(dict(cases())["components"])
    source = root / "components.pb"
    complete = min(oracle.winners)[:-1]
    for label, required, exact in (
        ("one", (3,), False), ("two", (24, 3), False), ("crossing", (3, 5), False),
        ("partial", (3,), True), ("full", complete, True),
    ):
        args = ["--source", source, "--tight-covers"]
        filters = "".join(f"{m:x}\n" for m in required)
        if exact:
            path = root / f"{label}.txt"
            path.write_text(filters)
            args.extend(["--contains", path])
        else:
            for m in required:
                args.extend(["--require", f"{m:x}"])
        eligible = {k for k in oracle.winners if set(required) <= set(k)
                    and (not exact or len(k) == len(required) + 1)}
        args.extend(["--multiset", "--samples", "48", "--seed", "72"])
        out = root / f"query-{label}"
        invoke(tool, "optimal-topologies", *args, "--out", out)
        invoke(tool, "verify-topologies", *args, "--result", out)
        result = json.loads((out / "RESULT.json").read_bytes())
        assert result["all_resolved"] and result["selected_trees"] == str(len(eligible)), (out, result)
        assert result["exact_membership"] is exact and result["conditions"] == len(required)
        assert (out / "conditions.tsv").read_text() == filters
        samples = (out / "samples.tsv").read_text().splitlines()
        scores = (out / "scores.tsv").read_text().splitlines()
        assert len(samples) == len(scores) == result["samples"] == (48 if eligible else 0)
        assert (out / "sample.pb").exists() == bool(eligible)
        for i, (tree, score) in enumerate(zip(samples, scores)):
            index, masks = tree.split("\t")
            k = tuple(sorted(int(m, 16) for m in masks.split(","))) + ((1 << oracle.n) - 1,)
            j, owner, cost = map(int, score.split("\t"))
            assert index == str(i) and i == j and k in eligible and cost == oracle.best
            paid = frozenset(result["covers"][owner]["paid_sites"])
            assert k in oracle.paying[paid]
        if label == "one":
            path = out / "scores.tsv"
            original = path.read_bytes()
            path.write_bytes(original.split(b"\n", 1)[1])
            invoke(tool, "verify-topologies", *args, "--result", out, reject=True)
            path.write_bytes(original)


def failures(tool, root):
    source, out = root / "triangle.pb", root / "triangle"
    args = ["--tight-covers", "--source", source, "--result", out]
    for name in ("RESULT.json", "hierarchy.tsv"):
        path = out / name
        original = path.read_bytes()
        if name == "RESULT.json":
            result = json.loads(original)
            result["covers"][1]["paid_sites"] = result["covers"][0]["paid_sites"]
            changed = (json.dumps(result, separators=(",", ":")) + "\n").encode()
        else:
            changed = original.split(b"\n", 1)[1]
        assert changed != original
        path.write_bytes(changed)
        invoke(tool, "verify-topologies", *args, reject=True)
        path.write_bytes(original)

    # A two-change witness for a single compatible one-change character.
    loose = root / "loose.pb"
    loose.write_bytes(literal("A", [("a", "C"), ("b", "C"), ("c", "A")]))
    for label, path, options in (("slack", loose, []), ("limited", source, ["--work", "1"]),
                                 ("unresolved", root / "ternary.pb", ["--require", "3"])):
        out = root / label
        invoke(tool, "optimal-topologies", "--source", path, "--tight-covers", *options,
               "--out", out, reject=True)
        assert not (out / "RESULT.json").exists(), out


if __name__ == "__main__":
    if not __debug__ or len(sys.argv) != 3:
        sys.exit("usage: python3 -B tests/topology_family/covers.py LARCH3 NEW_WORK_DIR")
    binary, directory = Path(sys.argv[1]).resolve(strict=True), Path(sys.argv[2]).resolve()
    directory.mkdir()
    counts = [run(binary, directory, label, panel) for label, panel in cases()]
    queries(binary, directory)
    failures(binary, directory)
    print(f"Checked {sum(counts)} tight covers in both modes, non-tight panels rejected = {counts.count(0)}")
