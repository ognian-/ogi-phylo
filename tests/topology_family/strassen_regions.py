"""d6 pilot on disjoint required subtrees. Inputs require verified A13 all-box output.

python3 -B tests/topology_family/strassen_regions.py R21_ARCHIVE A13_RUN/all OUT_DIR
See strassen_regions_check.py for the independent check and strassen_placement.py
for a composition with the complementary 40-tip responses.
"""

import argparse
from collections import Counter
from dataclasses import dataclass
from functools import cache, reduce
from itertools import combinations
from math import prod
from operator import or_
from pathlib import Path

from a13_disjunction import rows
from a13_response_junction import Fitch, recount
from boxes import constraints
from campaign import table
from independent import dataset, hierarchy
from joint import read
from optimal import check
from resumed import terminals


def offer(out, key, cost, ways):
    old = out.get(key)
    if old is None or cost < old[0]:
        out[key] = cost, ways
    elif cost == old[0]:
        out[key] = cost, old[1] + ways


@dataclass
class Local:
    total: int
    kept: int
    # Retain actual states, even where an outgoing edge cannot distinguish them.
    roots: dict


def local_masks(n, columns, region, need, ban):
    parts = hierarchy(n, sorted(need | {(1 << n) - 1}))
    leaves = [1 << i for i in range(n) if region >> i & 1]
    varied = [s for s, c in enumerate(columns, 1)
              if len({c[k.bit_length()] for k in leaves}) > 1]
    total = recount(region, need, ban)
    if not varied:
        return Local(total, total, {})
    fitch = Fitch([columns[s - 1] for s in varied])
    join = cache(fitch.join)
    solved = {k: {fitch.leaves[k]: (0, 1)} for k in leaves}
    for r, children in parts.items():
        if r & region != r:
            continue
        masks = [sum(k for i, k in enumerate(children) if subset >> i & 1)
                 for subset in range(1 << len(children))]
        cells = {}
        for subset, mask in enumerate(masks[1:], 1):
            if subset.bit_count() == 1:
                cells[subset] = solved[mask]
                continue
            dest = cells[subset] = {}
            if mask in ban:
                continue
            # One unordered root split of disjoint named children at a time.
            left = (subset - 1) & subset
            while left > subset - left:
                for x, (a, u) in cells[left].items():
                    for y, (b, v) in cells[subset - left].items():
                        p, changes = join(x, y)
                        offer(dest, p, a + b + changes, u * v)
                left = (left - 1) & subset
        solved[r] = cells[len(masks) - 1]

    # Only the outermost edge of this region is normalized. The outside
    # Fitch mask lies in the observed palette, including the fixed reference.
    exterior = reduce(or_, (v for k, v in fitch.leaves.items() if not k & region))
    candidates, prices = {}, {}
    for p, (cost, ways) in solved[region].items():
        common = p & exterior
        misses = fitch.empty(common)
        normalized = common | ((15 * misses) & exterior)
        price = cost + misses.bit_count()
        candidates[p] = normalized, price, ways
        prices[normalized] = min(price, prices.get(normalized, price))
    live = {p for p, cost in prices.items()
            if not any(cost - cheaper > len(varied) - fitch.empty(p & ~q).bit_count()
                       for q, cheaper in prices.items() if cheaper < cost)}
    roots = {s: Counter() for s in varied}
    kept = 0
    for p, (q, price, ways) in candidates.items():
        if q in live and price == prices[q]:
            kept += ways
            for i, s in enumerate(reversed(varied)):
                roots[s][(p >> (4 * i)) & 15] += ways
    check(0 < kept <= total and all(sum(v.values()) == kept for v in roots.values()),
          "invalid local counts")
    return Local(total, kept, roots)


def inputs(archive, current):
    plan = current / "plan-d6"
    report = read(plan / "disjoint.json")
    witness = archive / "candidate/panels/validation/cold/d6/solution/witness.pb"
    names, columns, *_ = dataset(witness, plan)
    n = len(names)
    boxes = terminals(plan)
    opt = {int(row["box"]): row for row in rows(plan / "optimal.tsv")}
    check(report["responses"] and not report["conditional"] and report["ceiling"] == 853 and
          n == 135 and len(boxes) == 216 and boxes.keys() == opt.keys() and
          sum(int(r["mass"]) for r in boxes.values()) == int(report["residual"]),
          "expected complete A13 d6 response panel")
    cut, = {int(r["cut"], 16) for r in opt.values()}
    check(cut.bit_count() == 95, "different cut")
    return n, columns, boxes, opt, cut


def regions(n, columns, boxes, opt, cut):
    @cache
    def solve(region, need, ban):
        return local_masks(n, columns, region, need, ban)

    for box, row in boxes.items():
        a, b = constraints(row, n)
        need = frozenset(m for m in a if m & cut == m)
        ban = frozenset(m for m in b if m & cut == m and all(m & r in (0, m, r) for r in need))
        check(cut in need and cut not in ban, "foreign region")
        parts = hierarchy(n, sorted(need | {(1 << n) - 1}))
        usable = [m for m in need if 3 <= m.bit_count() <= 16 and
                  all(len(g) <= 10 for k, g in parts.items() if k & m == k)]
        selected = sorted(m for m in usable if not any(m != k and m & k == m for k in usable))
        check(all(not x & y for x, y in combinations(selected, 2)), "overlapping regions")
        local = {m: solve(m, frozenset(r for r in need if m & r == r),
                          frozenset(r for r in ban if m & r == r)) for m in selected}
        total = int(opt[box]["cut_trees"])
        check(total == recount(cut, need, ban), "cut count disagrees")
        outside, rem = divmod(total, prod(t.total for t in local.values()))
        check(not rem and outside > 0, "region factorization failed")
        yield box, need, ban, local, total, outside * prod(t.kept for t in local.values())


def record(box, local, total, kept):
    return [box, ",".join(format(m, "x") for m in local),
            ",".join(str(t.total) for t in local.values()),
            ",".join(str(t.kept) for t in local.values()), total, kept]


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ("archive", "current", "out"):
        parser.add_argument(name, type=Path)
    args = parser.parse_args()
    args.out.mkdir(parents=True, exist_ok=True)
    records = [record(box, local, total, kept) for box, _, _, local, total, kept
               in regions(*inputs(args.archive, args.current))]
    table(args.out / "d6-regions.tsv", "box regions trees kept cut_trees cut_kept", records)
    print("Checked", len(records), "disjoint boxes")


if __name__ == "__main__":
    main()
