"""Cross-check A6/B6 controls and tabulate measurements.

python3 -B tests/topology_family/a6_report.py A6_RUN REPORT_DIR
"""

import csv
import sys
from decimal import Decimal
from pathlib import Path

from campaign import check, data, table


CASES = ("d2", "d5", "d6", "d7", "d8", "d10")


def name(case):
    return "target-d10" if case == "d10" else "plan-" + case


def records(path):
    with path.open() as stream:
        return list(csv.DictReader(stream, delimiter="\t"))


def ratio(a, b):
    return f"{Decimal(a) / Decimal(b):.12e}"


def costs(root):
    folder = root / "metrics"
    for path in sorted(folder.glob("*.json")):
        tag = path.stem
        if tag.endswith(".verify"):
            continue
        write = data(path)
        read = data(folder / (tag + ".verify.json"))
        op = write["operation"]
        verify = {"plan-topologies": "verify-plan", "optimal-topologies": "verify-topologies"}[op]
        check(write["complete"] and read["complete"] and read["operation"] == verify, tag)
        yield [tag, op, *(r[key] for r in (write, read) for key in ("work", "peak_bytes", "elapsed_ns"))]


def reuse(root):
    for case in CASES:
        tag = name(case)
        fresh, saved = (data(root / mode / tag / "frontier.json") for mode in ("seed", "reuse"))
        check(saved.pop("reused") is True and fresh.pop("reused") is False and fresh == saved, case)
        for file in ("binary.tsv", "joint.tsv", "hierarchy.tsv", "RESULT.json", "profiles.tsv"):
            check(len({(p / tag / file).read_bytes() for p in (root, root / "seed", root / "reuse")}) == 1,
                  f"{tag} mismatched {file}")
        first, second = (data(root / "metrics" / f"{mode}-{tag}.json") for mode in ("seed", "reuse"))
        yield [case, first["work"], second["work"], ratio(second["work"], first["work"]),
               first["peak_bytes"], second["peak_bytes"]]


def cases(root):
    for case in CASES:
        folder = root / name(case)
        plan = data(folder / "RESULT.json")
        f = data(folder / "frontier.json")
        base = int(plan["residual_refinements"])
        paired, closed, priced = (int(f[k + "_residual"]) for k in ("paired", "closed", "priced"))
        check(0 < priced <= closed <= paired <= base, case)
        leaves = records(folder / "partitions.tsv")
        prices = records(folder / "prices.tsv")
        check(len(leaves) == len(prices) == f["partition_count"], case)
        viable = [r for r, p in zip(leaves, prices) if p["rejected"] == "0"]
        check(len(viable) + f["partitions_rejected"] == len(leaves) and
              sum(int(r["mass"]) for r in viable) == priced, case)
        m = f["candidates"]
        check(min(f["pair_budget"], m * (m - 1) // 2) == f["pair_count"], case)
        yield [case, f["ceiling"], m, m * (m - 1) // 2, f["pair_count"], f["pair_cases_rejected"],
               f["required_clades"], f["forbidden_clades"], f["closure_required"], f["closure_forbidden"],
               len(leaves), len(viable), f["active_sites"], f["max_arity"], f["max_types"], f["max_cells"],
               *(max(int(r[k]) for r in viable) for k in ("arity", "types", "max_cells")),
               ratio(priced, base), ratio(priced, plan["remaining_refinements"]), base, paired, closed, priced]


def charts(root):
    for case in ("d5", "d7", "d8"):
        folder = root / name(case)
        baseline = (root / "multiset-d5") if case == "d5" else folder
        old = data(baseline / "frontier.json")["multiset"]
        new = data(folder / "frontier.json")["partitioned"]
        prev = Path(__file__).resolve().parents[2] / "publication/A4-B4"
        grammar = data(prev / f"{case}-grammar.json")
        check(new["score"] == old["score"] == grammar["score"] and
              new["trees"] == old["trees"] == grammar["distinct_topologies"], case)
        if case in ("d7", "d8"):
            direct = data(root / case / "RESULT.json")
            check(direct["minimum_changes"] == new["score"] and direct["represented_trees"] == new["trees"]
                  and direct["global_coverage"], case)
        yield [case, new["score"], new["trees"],
               *(r[k] for r in (old, new) for k in ("cells", "profiles", "joins", "pruned", "work")),
               ratio(new["work"], old["work"])]


def facts(root):
    for case in CASES:
        for record in records(root / name(case) / "closure.tsv"):
            if int(record["rejected"]):
                decision = "required" if record["record"] == "positive" else "forbidden"
                yield [case, record["target"], decision, record["site"], record["perfect"], record["positive"],
                       record["direct_n"], record["direct_d"], record["packed_n"], record["packed_d"]]


if __name__ == "__main__":
    root, dest = map(Path, sys.argv[1:])
    dest.mkdir(exist_ok=True)
    metrics = list(costs(root))
    check(len(metrics) == 21, "missing or surplus native run pairs")
    table(dest / "metrics.tsv", "case operation work peak_bytes elapsed_ns verify_work verify_peak_bytes "
          "verify_elapsed_ns", metrics)
    table(dest / "reuse.tsv", "case fresh_work reuse_work work_fraction fresh_peak_bytes reuse_peak_bytes",
          reuse(root))
    table(dest / "frontiers.tsv", "case ceiling candidates possible_pairs tested_pairs rejected_branches "
          "required forbidden additional_required additional_forbidden partitions viable active max_arity "
          "max_types max_cells viable_arity viable_types viable_cells fraction_of_A5 fraction_of_initial "
          "A5_residual paired_residual closed_residual priced_residual", cases(root))
    table(dest / "charts.tsv", "case score trees cells profiles joins pruned work partition_cells "
          "partition_profiles partition_joins partition_pruned partition_work work_fraction", charts(root))
    table(dest / "facts.tsv", "case ceiling decision site rejected_perfect rejected_positive direct_n "
          "direct_d packed_n packed_d", facts(root))
