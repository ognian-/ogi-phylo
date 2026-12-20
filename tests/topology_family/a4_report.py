"""Cross-check A4 receipts and tabulate paired B4 runs after the independent audits.

python3 -B tests/topology_family/a4_report.py CAMPAIGN WORK_DIR
"""

import csv
import sys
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
                  "optimal-topologies": "verify-topologies"}[op]
        check(write["complete"] and read["complete"] and read["operation"] == verify, name)
        yield [name, op, *(r[key] for r in (write, read) for key in ("work", "peak_bytes", "elapsed_ns"))]


def plans(root):
    for case in ("d5", "d7", "d8", "d10"):
        folder = root / ("target-d10" if case == "d10" else "plan-" + case)
        plan = data(folder / "RESULT.json")
        prev = data(root / "original" / folder.name / "RESULT.json")
        check(plan["certificate"] == prev["certificate"] and plan["mask_order"] == prev["mask_order"], case)
        if case in ("d7", "d8"):
            dag = data(root / case / "RESULT.json")
            full = data(root / ("binary-" + case) / "RESULT.json")
            check(dag["examined"] == 6 and dag["replay"] == "all_grammar_stars_sankoff", case)
            check(full["examined"] == int(dag["represented_trees"]) and
                  full["replay"] == "all_winners_sankoff", case)
            for record in (dag, full):
                del record["examined"], record["replay"]
            check(full == dag and dag["repacking"] == plan["repacking"], case)
            check(dag["forced_clades"] == plan["forced_clades"] and
                  dag["max_arity"] == plan["max_arity"], case)
        with (folder / "target.tsv").open() as stream:
            *branches, total = csv.DictReader(stream, delimiter="\t")
        excluded = [r for r in branches if int(r["rejected"])]
        check(total["record"] == "summary" and int(total["tested"]) == len(branches) and
              int(total["excluded"]) == len(excluded) and not int(total["rejected"]), case)
        yield [case, total["target"], prev["forced_clades"], sum(r["attempted"] for r in plan["rounds"]),
               len(plan["repacking"]), plan["forced_clades"], plan["max_arity"], len(branches), len(excluded),
               total["forbidden_clades"], sum(int(r["weight"]) for r in excluded),
               total["packed_n"], total["packed_d"]]


def trials(root):
    with (root / "search/optimize.tsv").open() as stream:
        rows = list(csv.DictReader(stream, delimiter="\t"))
    for tag in ("warm", "cold"):
        for policy in ("random", "tournament"):
            def group(label):
                return {x["seed"]: x for x in rows if x["case"] == tag and x["mode"] == label}
            left, right = group(policy), group(policy + "-locked")
            check(len(left) == 8 and left.keys() == right.keys(), "missing paired starts")
            delta = [int(right[k]["after"]) - int(left[k]["after"]) for k in left]
            changed = sum(left[k]["start_sha256"] != right[k]["start_sha256"] for k in left)
            yield [tag, policy, changed, sum(x < 0 for x in delta), delta.count(0), sum(x > 0 for x in delta),
                   sum(delta), *(min(int(x["after"]) for x in g.values()) for g in (left, right))]


if __name__ == "__main__":
    root, dest = map(Path, sys.argv[1:])
    dest.mkdir(exist_ok=True)
    records = list(metrics(root))
    check(len(records) == 30, "missing or surplus native run pairs")
    table(dest / "metrics.tsv", "case operation work peak_bytes elapsed_ns verify_work verify_peak_bytes "
          "verify_elapsed_ns", records)
    table(dest / "plans.tsv", "case ceiling initial_clades attempts repacked clades width tested excluded "
          "forbidden_clades excess_units joint_numerator joint_denominator", plans(root))
    table(dest / "paired.tsv", "case policy changed_starts wins ties losses sum_delta best_free best_locked",
          trials(root))
