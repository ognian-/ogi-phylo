"""Cross-check A5/B5 receipts and tabulate native measurements.

python3 -B tests/topology_family/a5_report.py CAMPAIGN WORK_DIR
"""

import csv
import sys
from collections import Counter
from decimal import Decimal
from pathlib import Path

from campaign import check, data, table


def metrics(root):
    folder = root / "metrics"
    for path in sorted(folder.glob("*.json")):
        name = path.stem
        if name.endswith(".verify"):
            continue
        write = data(path)
        read = data(folder / (name + ".verify.json"))
        op = write["operation"]
        verify = {"plan-topologies": "verify-plan", "query-grammar": "verify-grammar",
                  "optimal-topologies": "verify-topologies", "factor-grammar": "verify-factor"}[op]
        check(write["complete"] and read["complete"] and read["operation"] == verify, name)
        yield [name, op, *(r[key] for r in (write, read) for key in ("work", "peak_bytes", "elapsed_ns"))]


def charts(root):
    for case in ("d7", "d8", "d9"):
        product = root / case
        raw = data(root / ("direct-" + case) / "grammar.json")
        grammar = data(product / "grammar.json")
        factor = data(root / ("factor-" + case) / "RESULT.json")
        full = data(root / ("count-" + case) / "RESULT.json")
        part = data(root / ("query-" + case) / "RESULT.json")
        total = grammar["distinct_topologies"]
        check(raw["distinct_topologies"] == full["distinct_topologies"] == factor["represented_trees"]
              == total and int(total) == 3 * int(part["distinct_topologies"]), case)
        check(not factor["global_coverage"] and full["samples"] == part["samples"] == 64, case)
        check((root / ("factor-" + case) / "grammar.tsv").read_bytes() ==
              (product / "grammar.tsv").read_bytes(), case)
        for prefix in (("",) if case == "d9" else ("", "repack-", "joint-")):
            name = prefix + case
            dag = data(root / name / "RESULT.json")
            stats = dag["factor"]
            check(dag["global_coverage"] and dag["represented_trees"] == total and
                  dag["minimum_changes"] == grammar["score"] and stats["nodes"] == grammar["nodes"] and
                  (root / name / "grammar.tsv").read_bytes() == (product / "grammar.tsv").read_bytes(), name)
            if not prefix:
                check(stats == factor["factor"] and stats["input_nodes"] == raw["nodes"], case)
            yield [name, grammar["score"], total, part["distinct_topologies"],
                   *(dag[k] for k in ("forced_clades", "max_arity", "retired_informative_sites",
                                      "active_sites", "free_regions", "table_cells", "profiles", "joins")),
                   *(stats[k] for k in ("input_nodes", "input_edges", "nodes", "edges")),
                   *(dag[k] for k in ("chart_work", "factor_work", "replay_work")),
                   data(root / "metrics" / (name + ".json"))["work"]]


def plans(root):
    for case in ("d2", "d5", "d6", "d7", "d8", "d10"):
        folder = root / ("target-d10" if case == "d10" else "plan-" + case)
        plan = data(folder / "RESULT.json")
        with (folder / "joint.tsv").open() as stream:
            rows = list(csv.DictReader(stream, delimiter="\t"))
        final = rows[-1]
        kinds = Counter(r["record"] for r in rows)
        check(final["record"] == "summary" and int(final["round"]) == kinds["summary"] and
              len(rows) == int(final["tested"]) + kinds["summary"] and not int(final["rejected"]), case)
        # Rejection of one hypothesis proves its complement at this ceiling.
        decisions = {int(r["site"]): ("required" if r["record"] == "positive" else "forbidden")
                     for r in rows if r["record"] != "summary" and int(r["rejected"]) and r["states"] == "2"}
        with (folder / "binary.tsv").open() as stream:
            binary = [(kind, int(site), int(mask, 16)) for kind, site, mask in csv.reader(stream, delimiter="\t")]
        check(len(binary) == len(decisions) and {s: k for k, s, _ in binary} == decisions, case)
        need = {s: m for k, s, m in binary if k == "required"}
        if case in ("d7", "d8"):
            dag = data(root / ("joint-" + case) / "RESULT.json")
            check({r["site"]: r["mask"] | (r["mask_high"] << 64)
                   for r in dag["exclusions"] if r.get("joint")} == need and
                  dag["forced_clades"] == plan["forced_clades"] + len(need), case)
        before, after = plan["remaining_refinements"], plan["residual_refinements"]
        check(0 < int(after) <= int(before) and (bool(binary) or before == after), case)
        yield [case, final["target"], final["round"], final["tested"], final["perfect"], final["positive"],
               plan["forced_clades"], len(need), len(binary) - len(need), plan["max_arity"],
               final["packed_n"], final["packed_d"], f"{Decimal(after) / Decimal(before):.12e}", before, after]


if __name__ == "__main__":
    root, dest = map(Path, sys.argv[1:])
    dest.mkdir(exist_ok=True)
    records = list(metrics(root))
    check(len(records) == 27, "missing or surplus native run pairs")
    table(dest / "metrics.tsv", "case operation work peak_bytes elapsed_ns verify_work verify_peak_bytes "
          "verify_elapsed_ns", records)
    table(dest / "charts.tsv", "case score trees conditioned forced_clades max_arity retired_informative "
          "active_sites free_regions cells profiles joins raw_nodes raw_edges nodes edges chart_work "
          "factor_work replay_work total_work", charts(root))
    table(dest / "plans.tsv", "case ceiling rounds tested perfect positive initial_clades new_required "
          "forbidden initial_arity numerator denominator retained_fraction remaining_refinements "
          "residual_refinements", plans(root))
