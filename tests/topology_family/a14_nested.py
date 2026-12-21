"""Audit cross-box composition against the A13 controls and the new checked regional rows.

Run a14_regions.py --events on each output first. This verifier checks the
other cut side, the implications and the totals for both ablations.
"""

import argparse
from collections import Counter, defaultdict
from functools import cache
from pathlib import Path

from a6_report import ratio
from a13_cross import feasible
from a13_disjunction import EVENTS, RIVAL, rows
from boxes import constraints
from campaign import table
from joint import read
from optimal import check
from strassen_placement import prove, read_cross
from strassen_regions import inputs

PUBLICATION = Path(__file__).resolve().parents[2] / "publication"


def audit(root, full, mode):
    archive = root / "larch3-r21.e5SIe8JE"
    current = root / "larch3-A13-B13.Qmik1IPg"
    plan = current / "run/all"
    cross = current / "junction/final"
    n, columns, boxes, original, cut = inputs(archive, plan)
    sites, classes, _ = read_cross(cross)
    variants = {(int(r["box"]), int(r["class"])): r for r in rows(cross / "d6-cross-keys.tsv")}
    expected = {r["stage"]: int(r["upper"]) for r in rows(PUBLICATION / "A13-B13/d6-cross.tsv")}
    expected.update({r["method"]: int(r["upper"]) for r in rows(PUBLICATION / "strassen/d6-uppers.tsv")})
    expected["minimum"] = int(next(r["count"] for r in rows(PUBLICATION / "A13-B13/d6-disjunction.tsv")
                                   if r["test"] == "weighted"))
    out = full / mode
    report = read(out / "regions.json")
    check(report["reroot"] == (mode == "reroot") and report["score"] == 853, "unrelated regional bound")
    if mode == "palette":
        check((out / "regions.tsv").read_bytes() == (PUBLICATION / "strassen/d6-regions.tsv").read_bytes(),
              "changed regional pilot")
    keys = rows(out / "pool.tsv")
    check(len(keys) == 60 and len(classes) == 18, "different pooled panel")
    # Native prices leave out every site constant on the exterior including
    # the reference. The archived normalized prices charge one extra unit
    # when that constant letter is absent throughout the cut.
    omitted = [all(c[t] == c[0] for t in range(1, n + 1) if not cut >> (t - 1) & 1)
               for c in columns]
    offset = sum(not any(c[t] & c[0] for t in range(1, n + 1) if cut >> (t - 1) & 1)
                 for c, skip in zip(columns, omitted, strict=True) if skip)
    for pos, key in enumerate(keys, 1):
        i = int(key["class"])
        check(int(key["key"]) == pos, "unexpected response index")
        check([c == "0" for c in key["joint_masks"]] == omitted, "different exterior sites")
        if i:
            check(classes[i] == (int(key["price"]) + offset,
                                 tuple(int(key["joint_masks"][s-1], 16) for s in sites)),
                  "wrong class label or normalized cost")
        else:
            other = keys[int(key["rival_key"])-1]
            advantage = sum(bool(int(a, 16) & ~int(b, 16))
                            for a, b in zip(key["joint_masks"], other["joint_masks"], strict=True))
            check(int(key["price"]) - int(other["price"]) - advantage == int(key["strict_margin"]) > 0,
                  "non-strict pooled replacement")

    tips = [1 << i for i in range(n) if cut >> i & 1]
    sig = [tuple(columns[s-1][t.bit_length()] for t in tips) for s in sites]

    @cache
    def cover(need, i):
        # Independent site domains may enlarge the possible advantage.
        domains = feasible(n, cut, tips, need, sig)
        price, rival = classes[RIVAL]
        cost, target = classes[i]
        saving = sum(max(int(not m & y) - int(not m & x) for m in set(domain) - EVENTS.get(s, set()))
                     for s, x, y, domain in zip(sites, target, rival, domains, strict=True))
        check(cost - price > saving, "class can tie outside the proposed cover")
        return cost - price - saving

    decisions = defaultdict(list)
    for r in rows(out / "replacements.tsv"):
        box, i = int(r["box"]), int(r["class"])
        old = variants.pop((box, i))
        check(r["ways"] == old["ways"] and
              all(bool(int(r[t + "_gap"])) != bool(int(old[t])) for t in ("paired", "hierarchy", "combined")),
              "wrong complementary multiplicity or paired decision")
        if int(old["combined"]):
            decisions[box].append(r)
    check(not variants, "omitted classes")
    denom = sum(int(r["mass"]) for r in boxes.values())
    sums = Counter()
    cover_count = 0
    details = []
    components = []
    for reg, event, box in zip(rows(out / "regions.tsv"), rows(out / "events.tsv"), sorted(boxes), strict=True):
        check(int(reg["box"]) == int(event["box"]) == box, "misaddressed events")
        need = frozenset(m for m in constraints(boxes[box], n)[0] if m & cut == m)
        kept = int(reg["cut_kept"])
        sums["regions_only"] += kept * int(original[box]["joint_all"])
        sums["native_regions"] += kept * int(original[box]["joint_kept"])
        total = 0
        for r in decisions[box]:
            i, w = int(r["class"]), int(r["ways"])
            sums["combined_regions"] += kept * w
            bound = int(event["166"]) if i in (1, 2) else kept
            sums["site166"] += bound * w
            base = placed = bound
            if i in (9, 10):
                cover_count += 1
                check(int(r["cover_rival"]) == RIVAL and int(r["cover_gap"]) == cover(need, i),
                      "wrong necessary-event proof")
                bound = min(bound, sum(int(event[str(s)]) for s in EVENTS))
                if box in (4, 7):
                    prove(n, columns, cut, need, sites, classes)
                    check(r["placement_gap"] == "1", "lost strict placement proof")
                    base = bound
                    placed = bound = bound - int(event["H"])
            check(bound == int(r["retained"]), "different filtered count")
            sums["events"] += base * w
            sums["placement"] += placed * w
            total += bound * w
            components.append([mode, box, i, w, bound, bound * w, ratio(bound * w, int(report["upper"]))])
        sums["minimum_placement"] += total
        details.append([mode, box, total, ratio(total, denom)])
    check(cover_count == report["covers"] == 176, "wrong application count")
    result = []
    for r in rows(out / "uppers.tsv"):
        t, value = r["method"], int(r["upper"])
        check(int(r["denominator"]) == denom, "different ledger")
        if mode == "palette" or t not in sums:
            if t in expected:
                check(expected[t] == value, f"changed historical comparator {t}")
        if t in sums:
            check(sums[t] == value, f"wrong composed upper {t}")
        result.append([mode, t, value, denom, ratio(value, denom), r["boxes"]])
    check(int(report["upper"]) == sums["minimum_placement"] > 0 and
          {r[1] for r in result} == set(sums) | set(expected) and
          len(result) == len(set(sums) | set(expected)), "missing bounds")
    print(mode, "of ledger", ratio(int(report["upper"]), denom))
    return result, details, components


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("data", type=Path)
    parser.add_argument("full", type=Path)
    parser.add_argument("out", type=Path)
    args = parser.parse_args()
    summary, boxes, components = [], [], []
    for mode in ("palette", "reroot"):
        rows_, details, parts = audit(args.data, args.full, mode)
        summary.extend(rows_)
        boxes.extend(details)
        components.extend(parts)
    args.out.mkdir(parents=True, exist_ok=True)
    table(args.out / "d6-nested.tsv", "mode stage upper denominator fraction boxes", summary)
    table(args.out / "d6-boxes.tsv", "mode box upper fraction_of_ledger", boxes)
    table(args.out / "d6-components.tsv", "mode box class exterior interior_upper upper share_of_upper", components)


if __name__ == "__main__":
    main()
