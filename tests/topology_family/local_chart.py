#!/usr/bin/env python3
"""Check A11 local charts by enumerating named subsets on the R21 observations.

Run python3 -B tests/topology_family/local_chart.py R21_ARCHIVE A10_RUN A11_RUN OUT_DIR.
The subtree attaches directly to the reference, so its score describes this
experiment alone. It does not impose a lower bound on the outside tree.
"""

import argparse
import csv
from collections import Counter
from fractions import Fraction
from functools import lru_cache
from pathlib import Path

from independent import dataset, hierarchy
from joint import read
from optimal import check
from profiles import CASES, masks
from projections import records
from resumed import live
from target import number


LOCAL = "box mask tips arity required forbidden active score trees refinements cells profiles joins work".split()


def select(n, required, max_arity=11):
    """Independently check the size and arity of each whole candidate subtree."""
    parts = hierarchy(n, sorted(required | {(1 << n) - 1}))
    eligible = [m for m in required if m.bit_count() <= 20 and
                all(len(children) <= max_arity for x, children in parts.items() if x & m == x)]
    return min(eligible, key=lambda x: (-len(parts[x]), -x.bit_count(), x), default=0)


def solve(columns, root, need, ban):
    """Enumerate each bipartition of named children exactly once.

    A profile stores four bit sets of sites, one per optimal incoming state.
    At equal profiles keep the minimum and add the counts of ties. A separate
    scalar recurrence counts every legal tree, including suboptimal ones.
    """
    ranks = [i for i in range(root.bit_length()) if root >> i & 1]

    def local(m):
        return sum(1 << i for i, t in enumerate(ranks) if m >> t & 1)

    n = len(ranks)
    parts = hierarchy(n, sorted(local(m) for m in need | {root}))
    forbidden = {local(m) for m in ban}
    fixed = active = 0
    varying = []
    for original in columns:
        col = [original[0]] + [original[i + 1] for i in ranks]
        counts = Counter(col)
        if sum(v > 1 for v in counts.values()) < 2:
            fixed += len(counts) - 1
            continue
        # The native active count drops required binary supports. Keep them
        # in the independent score calculation and check the statistic too.
        nonref = sum(1 << i for i, b in enumerate(col[1:]) if b != col[0])
        active += len(counts) != 2 or nonref not in parts
        varying.append(col)

    def profile(i):
        return tuple(sum(1 << s for s, col in enumerate(varying) if col[i] == b) for b in (1, 2, 4, 8))

    full = (1 << len(varying)) - 1

    @lru_cache(maxsize=16384)
    def join(x, y):
        a, b, c, d = (i & j for i, j in zip(x, y))
        changed = full ^ (a | b | c | d)
        merged = tuple(common | (changed & (i | j)) for common, i, j in zip((a, b, c, d), x, y))
        return merged, changed.bit_count()

    # Each table is (all refinements, {Fitch profile: (minimum, multiplicity)}).
    solved = {1 << i: (1, {profile(i + 1): (0, 1)}) for i in range(n)}
    for parent, kids in parts.items():
        cells = {}
        for subset in range(1, 1 << len(kids)):
            if subset.bit_count() == 1:
                cells[subset] = solved[kids[subset.bit_length() - 1]]
                continue
            here = sum(m for j, m in enumerate(kids) if subset >> j & 1)
            if here in forbidden:
                cells[subset] = 0, {}
                continue
            dest = {}
            total = 0
            # Of the two orders of a split, take the larger numeric mask first.
            left = (subset - 1) & subset
            while left > subset - left:
                a, xs = cells[left]
                b, ys = cells[subset - left]
                total += a * b
                for x, (cx, nx) in xs.items():
                    for y, (cy, ny) in ys.items():
                        z, extra = join(x, y)
                        cost = cx + cy + extra
                        if z not in dest or cost < dest[z][0]:
                            dest[z] = cost, nx * ny
                        elif cost == dest[z][0]:
                            dest[z] = cost, dest[z][1] + nx * ny
                left = (left - 1) & subset
            cells[subset] = total, dest
        solved[parent] = cells[(1 << len(kids)) - 1]

    total, dest = solved[(1 << n) - 1]
    ua = profile(0)
    scores = Counter()
    for x, (cost, ways) in dest.items():
        scores[fixed + cost + join(ua, x)[1]] += ways
    check(sum(scores.values()) > 0, "empty local chart")
    best = min(scores)
    return len(parts[(1 << n) - 1]), active, best, scores[best], total


def audit(archive, prior, current, tag):
    report = read(current / "disjoint.json")
    check(report["schema"] == "larch3.continuation.v1", "expected a continuation")
    ids = [number(x) for x in report["local_focus"].split(",")] if report["local_focus"] else []
    rows = list(records(current / "local.tsv", LOCAL))
    check(ids == sorted(set(ids)) == [number(r["box"]) for r in rows], "wrong local focus")
    if not ids:
        return
    pin, boxes = live(prior)
    check(report["premise_sha256"] == pin and set(ids) <= boxes.keys(), "foreign local box")
    check(report["source_sha256"] == read(prior / "RESULT.json")["source_sha256"], "foreign source")
    panel = "public" if tag == "d10" else "validation"
    witness = archive / "candidate/panels" / panel / "cold" / tag / "solution/witness.pb"
    names, columns, *_ = dataset(witness, prior)
    n = len(names)
    chart = lru_cache(maxsize=32)(lambda *args: solve(columns, *args))
    for box, row in zip(ids, rows):
        need, ban = (masks(boxes[box][k], n) for k in ("required", "forbidden"))
        root = select(n, need)
        check(number(row["work"]) > 0, "missing local work")
        if not root:
            check(all(row[k] == "-" for k in LOCAL[1:-1]), "unexpected local score")
            continue
        a, b = (frozenset(m for m in group if m != root and m & root == m) for group in (need, ban))
        arity, active, score, trees, total = chart(root, a, b)
        # A required subtree can be resolved independently of all other
        # junctions when counting admissible trees without a score cutoff.
        check(int(boxes[box]["mass"]) % total == 0, "local count does not divide box mass")
        expected = [f"{root:x}", root.bit_count(), arity, len(a), len(b), active, score, trees, total]
        check([row[k] for k in LOCAL[1:10]] == list(map(str, expected)), f"{tag} box {box} differs")
        for field in ("cells", "profiles", "joins"):
            number(row[field])
        yield [tag, box, boxes[box]["seed"], *expected, str(Fraction(trees, total)), row["work"]]


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ("archive", "prior", "current", "out"):
        parser.add_argument(name, type=Path)
    args = parser.parse_args()
    rows = []
    found = False
    for tag in CASES:
        folder = "target-d10" if tag == "d10" else f"plan-{tag}"
        if (args.current / folder).is_dir():
            found = True
            rows.extend(audit(args.archive, args.prior / folder, args.current / folder, tag))
    check(found, "no A11 runs")
    args.out.mkdir(parents=True, exist_ok=True)
    with (args.out / "local-audit.tsv").open("w") as stream:
        writer = csv.writer(stream, delimiter="\t", lineterminator="\n")
        writer.writerow(["case", "box", "seed", *LOCAL[1:10], "optimal_fraction", "work"])
        writer.writerows(rows)
    print(f"Verified {len(rows)} exact local charts")


if __name__ == "__main__":
    main()
