"""Exploratory one-donor ablations on the delayed pairs with strict gains at intake."""

import argparse
from itertools import product
from pathlib import Path

from construct_panel_donors import seal
from directed_oracle import native, parse_tree
from foundry_delay_grade import controls
from foundry_panel_audit import segment
from foundry_panel_runs import execute
from frontier_actions import digest, ledger, require, table
from geo_actions import affinity
from memory_panel_runs import lanes
from reach_panel_runs import pin
from survive_predict import read_rows


def run(q, cpus, check):
    root = q / "delay/single"
    if not check:
        root.mkdir(exist_ok=True)
    data = q / "delay/results.tsv"
    lock = q / "delay/audit.json"
    pin(lock)
    seal(root / "start.json", [lock, data, Path(__file__)], check)
    rows = {r["case"]: r for r in read_rows(data) if int(r["strict"])}
    originals, starts = controls(q / "panel")
    specs = {r["case"]: r for r in read_rows(q / "panel/roster.tsv")}

    def pay(job, cpu):
        case, i = job
        source = specs[case]
        previous = Path(starts[case]["folder"]) / "run/search-000000"
        require(
            digest(previous / "COMMIT.txt") == starts[case]["end_pin"], "missing prefix"
        )
        now = {
            **source,
            "snapshot": str(previous),
            "commit": starts[case]["end_pin"],
            "literal": digest(previous / "witness.pb"),
        }
        graph = native(Path(source["source"]))
        obs, *_ = parse_tree(graph, literal=True)
        pair = q / "delay/branches" / case / "step2/run"
        both = [
            e for e in ledger(pair) if e["event"] == "commit" and e["reason"] == "donor"
        ]
        donor = pair / f"donor-{i:06}.pb"
        early = originals[case, "compensation"]
        require(
            digest(donor)
            == digest(
                q / "panel/branches" / case / early["actual"] / "step0/run" / donor.name
            ),
            "wrong donor",
        )
        result = {
            "case": case,
            "donor": i + 1,
            "price": both[i]["offered_total"],
            "initial": rows[case]["score2"],
            "pair": rows[case]["both_admission"],
            "joint_end": rows[case]["score"],
            "no_end": originals[case, "path-first"]["score"],
        }
        for name, n in (("step2", 2), ("tail4", 4)):
            folder = root / case / str(i + 1) / name
            record, now, _ = execute(
                q, now, folder, 0, 5000000, n, [donor] if n == 2 else [], cpu, check
            )
            item, cp, _, previous = segment(
                folder, source, previous, (graph.reference, obs)
            )
            if n == 2:
                require(
                    digest(folder / "run/donor-000000.pb") == digest(donor)
                    and item["before"] == int(result["initial"]),
                    "unmatched singleton",
                )
                result["admission"] = item["admission"]
                result["score4"] = item["score"]
            else:
                result["score6"] = cp[-2]["price"]
                result["score"] = item["score"]
            for field in ("work", "proofs"):
                result[name + "_" + field] = item[field]
            for field in ("receipt", "ledger", "solve_cpu", "check_cpu"):
                result[name + "_" + field] = record[field]
        return result

    out = lanes(list(product(rows, range(2))), cpus, pay)
    path = root / "results.tsv"
    table(path, out, check=check or path.exists())
    print(len(out), digest(path))


if __name__ == "__main__":
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("q", type=Path)
    p.add_argument("--cpus", default="4,5,6,7,8,9")
    p.add_argument("--check", action="store_true")
    a = p.parse_args()
    run(a.q.resolve(), affinity(a.cpus), a.check)
