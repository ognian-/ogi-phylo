"""Retrospective audit of finite one-port exterior price menus. Python 3.10+."""

import argparse
import csv
import json
import sys
from collections import Counter
from functools import cache
from itertools import combinations
from math import gcd
from pathlib import Path

ALL = tuple(range(1, 16))


def read(path):
    return json.loads(path.read_text())


def panels(root):
    cohort = root / "startmat-demand-study.dgB1fmLn/cohort"
    for folder in (".", "wide", "width", "supply", "source_context"):
        directory = cohort / folder
        for path in sorted(directory.glob("features-*.json")):
            data = read(path)
            if folder == "supply":
                ext = read(cohort / "wide" / path.name)
                assert data["baseline"] == ext["baseline"]
                outer = {p["port"]: p for p in ext["ports"]}
                for p in data["ports"]:
                    q = outer[p["port"]]
                    assert q["named_leaf_set_sha256"] == p["named_leaf_set_sha256"]
                    p["exterior"] = q["exterior"]
                    p["coordinate_baselines"].extend(q["coordinate_baselines"])
            truth = {}
            label_glob = "labels-" + path.stem.removeprefix("features-") + "-*.json"
            for file in sorted((directory / "sealed").glob(label_glob)):
                for p in read(file)["ports"]:
                    assert p["port"] not in truth
                    truth[p["port"]] = p["matrix"]
            assert set(truth) == {p["port"] for p in data["ports"]}
            yield ("NNI" if folder == "." else folder), data, truth
    for ds in ["D1", "D4"]:
        yield ds, read(root / f"grammar-spectral-sieve/stalk/{ds}-FEATURES.json"), None


def rank(rows):
    """Integer elimination of the doubly anchored matrix, over the rationals."""
    pivots = {}
    for row in rows[1:]:
        v = [x - row[0] - y + rows[0][0] for x, y in zip(row, rows[0], strict=True)]
        for col, value in enumerate(v):
            if not value:
                continue
            if col not in pivots:
                pivots[col] = v
                break
            u = pivots[col]
            v = [a * u[col] - b * value for a, b in zip(v, u, strict=True)]
            divisor = gcd(*v) or 1
            v = [x // divisor for x in v]
    return len(pivots)


@cache
def width(domain, target, refs):
    # Maximize the sum of competitor minus target tolls on one common mask.
    if domain == ALL:
        # A worst-case mask can be a singleton in target. Count how many
        # competitors omit its least-covered state.
        if len(refs) == 1:
            return int(bool(target & ~refs[0]))
        a, b = refs
        return int(bool(target & ~(a | b))) + int(bool(target & ~(a & b)))
    return max(sum(int(not m & a) for a in refs) - len(refs) * int(not m & target) for m in domain)


def thin(masks, offsets, domains, order, count):
    # Delete one at a time so a tie cycle cannot delete all minimizers.
    assert count in (1, 2)
    active = dict.fromkeys(order)
    # ALL includes the full mask, so every remaining term is nonnegative.
    full = all(d == ALL for d in domains)
    for target in reversed(order):
        for refs in combinations((i for i in active if i != target), count):
            worst = sum(offsets[i] - offsets[target] for i in refs)
            for s, allowed in enumerate(domains):
                if full and worst >= count:
                    break
                b = masks[target][s]
                a = (masks[refs[0]][s],) if count == 1 else (masks[refs[0]][s], masks[refs[1]][s])
                if a[0] != b or a[-1] != b:
                    worst += width(allowed, b, a)
            if worst < count:
                del active[target]
                break
    return list(active)


def audit_port(port, baseline, truth):
    inside, outside = port["inside"], port["exterior"]
    # Rebuild the union of sparse tapes, including supply on the broad exterior.
    changes = {}
    for side, records in enumerate((inside, outside)):
        for row in records:
            for site, old, new in row["sparse_changes"]:
                recorded = changes.setdefault((side, site), old)
                assert 1 <= new <= 15 and recorded == old
    # Sites unchanged outside cancel for every comparison.
    sites = sorted(s for side, s in changes if side == 1)
    old_in = {s: m for s, m, _ in port["coordinate_baselines"]}
    for (side, s), m in changes.items():
        if side == 0:
            assert old_in[s] == m

    def expand(records, defaults):
        result = []
        for row in records:
            changed = {s: value for s, _, value in row["sparse_changes"]}
            result.append(tuple(changed.get(s, defaults[s]) for s in sites))
        return result

    # In supply, some sites occur only on the outside tape.
    inner = expand(inside, old_in)
    outer = expand(outside, {s: changes[1, s] for s in sites})
    offsets = [r["cost"] - outside[0]["cost"] for r in outside]

    def toll(i, j):
        return sum(not (m & e) for m, e in zip(inner[i], outer[j], strict=True))

    n, k = len(inside), len(outside)
    order = sorted(range(k), key=lambda j: (offsets[j], -sum(m.bit_count() for m in outer[j]), j))
    unique = {}
    for j in order:
        unique.setdefault(outer[j], j)
    same = list(unique.values())
    general = [ALL] * len(sites)
    actual = [tuple(sorted(set(col))) for col in zip(*inner, strict=True)]
    one = thin(outer, offsets, general, same, 1)
    two = thin(outer, offsets, general, one, 2)
    box = thin(outer, offsets, actual, two, 1)
    pair = thin(outer, offsets, actual, box, 2)
    # Construct and check the exact crossing prices only after choosing the menus.
    matrix = [
        [inside[i]["witness_price"] + offsets[j] + toll(i, j) - toll(i, 0) for j in range(k)]
        for i in range(n)
    ]
    assert matrix[0] == [r["witness_price"] for r in outside]
    assert matrix[0][0] == baseline
    if truth is not None:
        assert matrix == truth
    for menu in (same, one, two, box, pair):
        assert all(min(row[j] for j in menu) == min(row) for row in matrix)
    common_minimizers = set(range(k))
    for row in matrix:
        common_minimizers &= {j for j, score in enumerate(row) if score == min(row)}
    restricted = [[row[j] for j in pair] for row in matrix]
    return Counter(
        ports=1,
        cells=n * k,
        rows=k,
        same=len(same),
        all1=len(one),
        all2=len(two),
        box1=len(box),
        box2=len(pair),
        raw_rank=rank(matrix),
        final_rank=rank(restricted),
        multi=len(pair) > 1,
        needed=not common_minimizers,
        same_cells=n * len(same),
        all1_cells=n * len(one),
        all2_cells=n * len(two),
        box2_cells=n * len(pair),
    )


def main():
    if not __debug__:
        raise RuntimeError("The audit requires enabled Python assertions")
    for b in ALL:
        for a in ALL:
            for c in ALL:
                # The reverse order forces exhaustive evaluation in the general path.
                assert width(ALL, b, (a, c)) == width(ALL[::-1], b, (a, c))
    fixture = [(1, 4), (2, 4), (3, 8)]
    for k in (1, 2):
        survivors = thin(fixture, [0, 0, 1], [ALL, ALL], [0, 1, 2], k)
        assert survivors == ([0, 1, 2] if k == 1 else [0, 1])
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument(
        "archive", type=Path, nargs="?", default=Path.home() / "github/ogi-phylo-results"
    )
    root = parser.parse_args().archive
    out = csv.writer(sys.stdout, delimiter="\t", lineterminator="\n")
    totals = Counter()
    for name, data, truth in panels(root):
        counts = Counter()
        for p in data["ports"]:
            counts.update(audit_port(p, data["baseline"], truth and truth[p["port"]]))
        if not totals:
            out.writerow(["panel", "base", *counts])
        totals.update(counts)
        out.writerow([name, data["baseline"], *counts.values()])
    out.writerow(["total", "-", *totals.values()])


if __name__ == "__main__":
    main()
