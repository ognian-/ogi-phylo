"""A14 optional placement follow-up, still using the original palette-filtered d6 pilot.

python3 -B tests/topology_family/a14_events.py R21_ARCHIVE A13_RUN/all CROSS_DIR OUT_DIR
"""

from argparse import ArgumentParser
from math import prod
from pathlib import Path

from a13_cross import feasible
from a13_disjunction import EVENTS, RIVAL, TARGETS, rows
from a13_response_junction import recount
from campaign import table
from independent import hierarchy
from optimal import check
from strassen_placement import K, frequency, prove, read_cross
from strassen_regions import inputs, regions

# Root alternatives are disjoint because each complement contains several child units.
Q = 0x1000000000000000
R = 0x4000000
S = 0x80400000000


def audit(n, columns, sites, classes, cut, need, ban, local):
    prove(n, columns, cut, need, sites, classes)
    kids = hierarchy(n, sorted(need | {(1 << n) - 1}))[cut]
    check({Q, R, S, K} <= set(kids) and len(kids) > 2, "non-disjoint root alternatives")
    tips = [1 << i for i in range(n) if cut >> i & 1]
    sig = [tuple(columns[s-1][t.bit_length()] for t in tips) for s in sites]
    for placement, deductions in ((Q, (735, 1170)), (R, (1692,)), (S, (1692,))):
        complement = cut ^ placement
        check(all((w & placement) in (0, w) for w in local), "placement splits a region")
        extra = need | {complement}
        effective = frozenset(b for b in ban if b & complement in (0, b, complement))
        domains = dict(zip(sites, feasible(n, cut, tips, extra, sig), strict=True))
        if placement in (Q, R):
            # These placements already have a different covering event.
            forced = 1692 if placement == Q else 891
            check(set(domains[forced]) <= EVENTS[forced], "missing covering event")
        else:
            # S excludes the first three events. Even a match at 1692
            # cannot supply the needed unit of saving in this placement.
            for site in (735, 891, 1170):
                check(not set(domains[site]) & EVENTS[site], "unexpected earlier match")
            price, rival = classes[RIVAL]
            for _, cls in TARGETS:
                cost, target = classes[cls]
                saving = sum(max(int(not m & y) - int(not m & x) for m in domains[s])
                             for s, x, y in zip(sites, target, rival, strict=True))
                check(saving == 0 < cost - price == 1, "failed strict placement exclusion")
        total = recount(cut, extra, effective)
        exterior, rem = divmod(total, prod(t.total for t in local.values()))
        check(not rem and total, "nonfactorable placement")
        placed = exterior * prod(t.kept for t in local.values())
        for s in deductions:
            dist = frequency(n, columns, cut, extra, effective, local, s)
            check(sum(dist.values()) == placed, "weighted counts disagree")
            overlap = sum(dist.get(x, 0) for x in EVENTS[s])
            check(0 < overlap <= placed, "vacuous placement")
            yield [hex(placement), s, placed, overlap]


def main():
    parser = ArgumentParser(description=__doc__)
    for name in ("archive", "current", "cross", "out"):
        parser.add_argument(name, type=Path)
    args = parser.parse_args()
    args.out.mkdir(parents=True, exist_ok=True)
    data = inputs(args.archive, args.current)
    n, cols, _, _, cut = data
    sites, classes, weights = read_cross(args.cross)
    target_boxes = {b: cls for b, cls in TARGETS}
    panel = {}
    multiplier = 0
    for b, need, ban, local, trees, kept in regions(*data):
        if b not in target_boxes:
            continue
        cls = target_boxes[b]
        check(list(weights[b]) == [cls] and weights[b][cls][1] == trees, "different outer responses")
        panel[b] = need, ban, local
        multiplier += weights[b][cls][0]
    check(panel.keys() == target_boxes.keys() and panel[4] == panel[7], "different projections")
    results = list(audit(n, cols, sites, classes, cut, *panel[4]))
    previous = Path(__file__).resolve().parents[2] / "publication/strassen/d6-uppers.tsv"
    prior, = (r for r in rows(previous) if r["method"] == "placement")
    deduction = multiplier * sum(row[3] for row in results)
    print("relative reduction", deduction / int(prior["upper"]),
          "new upper", int(prior["upper"]) - deduction)
    table(args.out / "d6-extra-events.tsv", "root_child site placed deducted", results)


if __name__ == "__main__":
    main()
