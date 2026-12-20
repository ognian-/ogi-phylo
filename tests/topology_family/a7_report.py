"""Reconstruct the live partition history from verified A7/B7 receipts.

python3 -B tests/topology_family/a7_report.py A7_RUN REPORT_DIR
"""

from collections import Counter
from decimal import Decimal
from pathlib import Path
import sys

from a6_report import CASES, costs, name, records
from campaign import check, data, table


def ratio(a, b):
    return f"{Decimal(a) / Decimal(b):.12e}" if b else "-"


def summarize(folder, case, stages, decisions, controls, choices):
    frontier = data(folder / "frontier.json")
    report = data(folder / "adaptive.json")
    prior = data(Path(__file__).resolve().parents[2] / "publication/A6-B6" /
                 (case.removeprefix("control-") + "-frontier.json"))
    baseline = int(prior["priced_residual"])
    roots, n = report["roots"], report["splits"]
    nodes = records(folder / "adaptive.tsv")
    prices = records(folder / "bounds.tsv")
    check(roots == frontier["partition_count"] - frontier["partitions_rejected"] and
          len(nodes) == len(prices) == roots + 2*n == report["nodes"] and
          report["ceiling"] == prior["ceiling"] == frontier["ceiling"], case)
    initial = sum(int(r["mass"]) for r in nodes[:roots])
    check(initial == int(frontier["priced_residual"]), case)
    live = {k + 1: r for k, r in enumerate(nodes[:roots])}
    limit = max(int(r["max_cells"]) for r in live.values())

    def changes(child):
        sizes = Counter()
        for r in lookahead:
            size = int(nodes[int(r["node"]) - 1]["max_cells"])
            value = int(r[child])
            sizes["smaller" if value < size else "same" if value == size else "larger"] += 1
        return [sizes[k] for k in ("smaller", "same", "larger")]

    lookahead = records(folder / "lookahead.tsv")
    check(len(lookahead) == report["candidates"], "missing lookahead")
    choices.append([case, len(lookahead), *changes("perfect"), *changes("positive")])

    def stage(label, steps):
        count = sum(int(r["mass"]) for r in live.values())
        arity, types, cells = (max((int(r[field]) for r in live.values()), default=0)
                               for field in ("arity", "types", "max_cells"))
        stages.append([case, label, steps, len(live), arity, types, cells, ratio(limit, cells),
                       ratio(count, initial), ratio(count, baseline), count])
        return count, arity, types, cells

    stage("pairs", 0)
    live = {i: r for i, r in live.items() if r["status"] != "rejected"}
    left, arity, types, cells = stage("bounds", 0)
    counts, child_counts = Counter(), Counter()
    for step in range(1, n + 1):
        index = roots + 2 * (step - 1)
        a, b = nodes[index:index + 2]
        parent = live.pop(int(a["parent"]))
        check(parent["status"] == "split" and parent["split"] == a["site"] == b["site"] and
              a["parent"] == b["parent"] and a["branch"] == "perfect" and b["branch"] == "positive" and
              int(a["mass"]) + int(b["mass"]) == int(parent["mass"]), f"{case} split {step}")
        # Measure chart changes separately from the weight of the excluded trees.
        size = int(parent["max_cells"])
        counts["negative_changed"] += int(b["max_cells"]) != size
        counts["perfect_smaller"] += int(a["max_cells"]) < size
        keep = 0
        for offset, row in enumerate((a, b), 1):
            if row["status"] != "rejected":
                live[index + offset] = row
                keep += 1
            else:
                counts[row["branch"] + "_excluded"] += 1
        child_counts[keep] += 1
        if step == n or step & (step - 1) == 0:
            previous = left
            left, arity, types, cells = stage("adaptive", step)
            check(left <= previous, f"{case} gained named trees")
    check(all(r["status"] == "open" for r in live.values()) and len(live) == report["open"] and
          (str(left), arity, types, str(cells)) ==
          (report["residual"], report["max_arity"], report["max_types"], report["max_cells"]), case)
    decisions.append([case, frontier["pair_count"], frontier["pair_cases_rejected"], roots,
                      sum(r["status"] == "rejected" for r in nodes[:roots]), report["candidates"], n,
                      counts["perfect_smaller"], counts["negative_changed"], counts["perfect_excluded"],
                      counts["positive_excluded"], *(child_counts[k] for k in range(3)), len(live),
                      report["ranking_work"], report["pricing_work"], report["projection_work"]])

    if "partitioned" not in frontier:
        return
    totals = frontier["partitioned"]
    check((report["score"], report["trees"]) == (totals["score"], totals["trees"]) ==
          (prior["partitioned"]["score"], prior["partitioned"]["trees"]), case)
    original = {r["leaf"]: r for r in records(folder / "partitions.tsv")}
    projections = records(folder / "projections.tsv")
    checks = {r["node"]: r for r in projections if r["sites"] == "-"}
    summaries = {r["node"]: r for r in projections if r["sites"] != "-"}
    for i, row in enumerate(nodes[:roots]):
        key, leaf = row["node"], row["leaf"]
        summary, lp = checks[key], prices[i]
        sites = len(summaries[key]["sites"].split(",")) if key in summaries else 0
        winners = sum(int(r["trees"]) for r in live.values() if r["leaf"] == leaf)
        check(winners == int(original[leaf]["trees"]), case)
        controls.append([case, leaf, report["ceiling"], row["active"], sites, summary["floor"],
                         summary["lower"], summary["work"], lp["packed_n"], lp["packed_d"], lp["work"],
                         row["projection_rejected"], row["lp_rejected"], winners])


def main(root, dest):
    dest.mkdir(exist_ok=True)
    stages, decisions, controls, choices = [], [], [], []
    for case in (*CASES, "control-d10"):
        path = root / (case if case.startswith("control") else name(case))
        summarize(path, case, stages, decisions, controls, choices)
    table(dest / "stages.tsv", "case stage splits open arity types max_cells cells_reduction "
          "fraction_after_pairs fraction_of_a6 refinements", stages)
    table(dest / "decisions.tsv", "case tested_pairs rejected_branches roots roots_excluded candidates "
          "splits perfect_smaller positive_changed perfect_excluded positive_excluded neither_live "
          "one_live both_live open ranking_work pricing_work projection_work", decisions)
    table(dest / "controls.tsv", "case leaf target active selected singles projection projection_work "
          "packed_n packed_d pricing_work projection_rejected lp_rejected winners", controls)
    table(dest / "lookahead.tsv", "case eligible perfect_smaller perfect_same perfect_larger "
          "positive_smaller positive_same positive_larger", choices)
    table(dest / "metrics.tsv", "case operation work peak_bytes elapsed_ns verify_work verify_peak_bytes "
          "verify_elapsed_ns", costs(root))


if __name__ == "__main__":
    main(*map(Path, sys.argv[1:]))
