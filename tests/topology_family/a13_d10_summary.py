#!/usr/bin/env python3
"""Condense audited d10 absence experiments into one row per selected input.

Run python3 -B tests/topology_family/a13_d10_summary.py A13_AUDIT_DIR OUTPUT.tsv
after a13_audit.sh. Percentages use exact counts before decimal formatting.
"""

import argparse
import csv
from collections import Counter, defaultdict
from pathlib import Path

from a13_d10_absence import OUTPUT
from optimal import check
from projections import records


FIELDS = ("policy mass_rank a7_node a12_box a13_root questions probes prefix first last "
          "mode numerator denominator rejected initial_pct menu_floor_pct absent_pct "
          "other_excluded_pct kept_pct final_share_pct open max_cells spent").split()
HISTORY = ("a7_node a12_box visited_by live_a13_boxes family_share matched_a13_box "
           "starts starts_at629 outcomes outcomes_at629").split()


def pct(n, d):
    check(0 <= n <= d and d > 0, "invalid count fraction")
    return f"{100 * n / d:.10g}"


def summary(root, policy):
    folder = root / policy / "d10"
    groups = defaultdict(list)
    for row in records(folder / "absence.tsv", OUTPUT):
        groups[int(row["box"])].append(row)
    visits = {int(r["a12_box"]): r for r in records(folder / "tracking/visits.tsv")}
    initial = sum(int(r["initial"]) for r in visits.values())
    final = sum(int(r["mass"]) for r in visits.values())
    order = sorted(visits, key=lambda i: (-int(visits[i]["initial"]), i))
    expected = {28, 51, 56, 63}
    if policy == "broad":
        expected = set(order[:40])
        target = 999 * initial
        top = sum(int(visits[i]["initial"]) for i in expected)
        check(1000 * (top - int(visits[order[39]]["initial"])) < target <= 1000 * top,
              "broad does not select the shortest prefix covering 99.9%")
    check(set(groups) == expected, f"unexpected {policy} scope")
    for rank, i in enumerate(order, 1):
        if i not in groups:
            continue
        visit, rows = visits[i], groups[i]
        first = rows[0]
        chosen = next((r for r in rows if r["first_rejection"] == "1"), rows[-1])
        mass, kept = int(chosen["mass"]), int(visit["mass"])
        absent = int(chosen["exact"])
        check(chosen["seed"] == visit["a7_node"] and visit["initial"] == chosen["mass"],
              "absence receipt disagrees with visit")
        if policy == "absence":
            check(kept == mass, "diagnostic changed the live family")
            other = "-"
        else:
            check(chosen is rows[-1] and visit["mode"] == "chain", "incomplete chain")
            if chosen["rejected"] == "0":
                check(kept == mass, "unjustified partition")
            other = pct(mass - kept - int(chosen["rejected"]) * absent, mass)
        yield (policy, rank, chosen["seed"], i, visit["a13_root"], chosen["questions"],
               len(rows), chosen["prefix"], f'{first["site"]}/{first["states"]}',
               f'{chosen["site"]}/{chosen["states"]}', chosen["mode"], chosen["numerator"],
               chosen["denominator"], chosen["rejected"], pct(mass, initial),
               pct(int(chosen["menu_minimum"]), mass), pct(absent, mass), other, pct(kept, mass),
               pct(kept, final), visit["boxes"], visit["max_cells"], visit["spent"])


def history(root):
    """Keep A4 displayed-tree labels separate from exact candidate counts."""
    folder = root / "broad/d10/tracking"
    visits = {int(r["a12_box"]): r for r in records(folder / "visits.tsv")}
    total = sum(int(r["mass"]) for r in visits.values())
    groups = defaultdict(Counter)
    for r in records(folder / "trials.tsv"):
        if r["a13_open"] == "1":
            key = int(r["a12_box"]), int(r["a13_box"])
            groups[key][r["phase"]] += 1
            if r["score"] == "629":
                groups[key][r["phase"] + "_629"] += 1
    for (i, j), labels in sorted(groups.items()):
        v = visits[i]
        check(str(j) in v["a13_boxes"].split(","), "label outside the surviving family")
        yield (v["a7_node"], i, v["mode"], v["a13_boxes"], f'{int(v["mass"]) / total:.12g}',
               j, labels["before"], labels["before_629"], labels["after"], labels["after_629"])


def write(path, fields, rows):
    with path.open("w", newline="") as stream:
        writer = csv.writer(stream, delimiter="\t", lineterminator="\n")
        writer.writerow(fields)
        writer.writerows(rows)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("audits", type=Path)
    parser.add_argument("output", type=Path)
    parser.add_argument("--history", type=Path, help="write A4 labels on the broad continuation")
    args = parser.parse_args()
    rows = [row for p in ("absence", "chain", "narrow", "broad") for row in summary(args.audits, p)]
    write(args.output, FIELDS, rows)
    if args.history:
        write(args.history, HISTORY, list(history(args.audits)))


if __name__ == "__main__":
    main()
