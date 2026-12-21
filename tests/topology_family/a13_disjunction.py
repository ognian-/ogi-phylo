#!/usr/bin/env python3
"""A13 exploratory disjunctive pilot on two d6 boxes, after a13_weighted.py.

Run python3 -B tests/topology_family/a13_disjunction.py R21_ARCHIVE A13_RUN/all CROSS_DIR WEIGHTED_DIR OUT_DIR.
The cross and weighted replays are premises. This fixed test does no event selection.
"""

import argparse
import csv
from pathlib import Path

from a6_report import ratio
from a13_cross import feasible
from a13_weighted import distribution
from boxes import constraints
from campaign import table
from independent import dataset
from optimal import check
from resumed import terminals


# One-based original site positions and literal DNA root masks.
EVENTS = {735: {1}, 891: {5}, 1170: {1, 9}, 1692: {1, 5}}
TARGETS = {(4, 10), (7, 9)}
RIVAL = 3


def rows(path):
    with path.open() as stream:
        return list(csv.DictReader(stream, delimiter="\t"))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ("archive", "current", "cross", "weighted", "out"):
        parser.add_argument(name, type=Path)
    args = parser.parse_args()
    plan = args.current / "plan-d6"
    witness = args.archive / "candidate/panels/validation/cold/d6/solution/witness.pb"
    names, columns, *_ = dataset(witness, plan)
    n = len(names)
    boxes = terminals(plan)
    total = sum(int(row["mass"]) for row in boxes.values())
    projections = set()
    for box, _ in TARGETS:
        need, ban = constraints(boxes[box], n)
        cut, = (m for m in need if m.bit_count() == 95)
        required = frozenset(m for m in need if m & cut == m)
        banned = frozenset(m for m in ban if m & cut == m and all(m & r in (0, m, r) for r in required))
        projections.add((required, banned))
    check(len(projections) == 1, "different legal cut trees")
    projection = projections.pop()
    tips = [1 << i for i in range(n) if cut >> i & 1]

    sites = [int(r["site"]) for r in rows(args.cross / "d6-cross-sites.tsv")]
    check(len(sites) == len(set(sites)) == 34 and EVENTS.keys() <= set(sites), "different site set")
    classes, weights = {}, {}
    for r in rows(args.cross / "d6-cross-keys.tsv"):
        key = int(r["class"])
        data = int(r["score"]), tuple(int(x, 16) for x in r["states"])
        check(data == classes.setdefault(key, data) and len(data[1]) == len(sites), "inconsistent class")
        if int(r["combined"]):
            pair = int(r["box"]), key
            check(pair not in weights, "duplicate contribution")
            weights[pair] = int(r["ways"]), int(r["cut_trees"])
    check({t for t in weights if t[0] in (4, 7)} == TARGETS, "unexpected targets")
    signatures = [tuple(columns[s - 1][tip.bit_length()] for tip in tips) for s in sites]
    domains = feasible(n, cut, tips, projection[0], signatures)
    # Test the complement of the four-event union. Allow each site its
    # own cut topology and ignore internal bans here. This only enlarges
    # the maximum possible stem saving.
    rival_cost, rival = classes[RIVAL]
    for _, key in TARGETS:
        cost, masks = classes[key]
        advantage = 0
        for site, a, b, domain in zip(sites, masks, rival, domains, strict=True):
            remaining = set(domain) - EVENTS.get(site, set())
            advantage += max(int(not (m & b)) - int(not (m & a)) for m in remaining)
        check(cost - rival_cost == 1 and advantage == 0, "disjunction failed")

    ways = sum(weights[t][0] for t in TARGETS)
    trees, = {weights[t][1] for t in TARGETS}
    # Rebuild the existing weighted total to verify precisely which
    # multiplicities can be replaced by the disjunctive upper bound.
    limits = {t: count for t, (_, count) in weights.items()}
    for row in rows(args.weighted / "d6-weighted-events.tsv"):
        pair = int(row["box"]), int(row["class"])
        if pair in limits:
            limits[pair] = min(limits[pair], int(row["kept"]))
    before = sum(weights[t][0] * limit for t, limit in limits.items())
    published, = (int(r["upper"]) for r in rows(args.weighted / "d6-weighted.tsv")
                  if r["stage"] == "combined" and r["method"] == "minimum")
    check(before == published and all(limits[t] == trees for t in TARGETS), "unexpected weighted basis")

    counts = []
    for site, event in EVENTS.items():
        freq = distribution(n, cut, tips, projection, signatures[sites.index(site)])
        check(sum(freq.values()) == trees, "cut frequencies inconsistent")
        count = sum(freq.get(m, 0) for m in event)
        counts.append([site, ",".join(map(str, sorted(event))), count, trees, ratio(count, trees)])
    bound = sum(row[2] for row in counts)
    check(0 < bound < trees, "vacuous pilot")
    after = before - ways * (trees - bound)
    check(0 < after <= before, "invalid substitution")
    counts.append(["union_bound", "-", bound, trees, ratio(bound, trees)])
    counts.append(["weighted", "-", before, total, ratio(before, total)])
    counts.append(["pilot", "-", after, total, ratio(after, total)])
    args.out.mkdir(parents=True, exist_ok=True)
    table(args.out / "d6-disjunction.tsv", "test masks count denominator fraction", counts)
    print(f"Four-event bound {ratio(bound, trees)} on two boxes, panel upper {ratio(after, total)}")


if __name__ == "__main__":
    main()
