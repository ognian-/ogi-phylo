"""Measure four-job productivity and test a structural fourth-job predictor.

The rule comes from E0. Freeze it and the E0 rows before opening the E3–E4
outcomes. The only predictor input is the third committed witness topology.
No later score or selected forecast enters the prediction.
"""

import argparse
import csv
import itertools
from collections import Counter
from concurrent.futures import ProcessPoolExecutor
from pathlib import Path

from directed_oracle import native, parse_tree
from frontier_actions import digest, ledger, read, require, table, write
from geo_actions import affinity

RULE = "Predict a strict job-four improvement exactly when the job-three witness has a node with more than two children."


def decision(path):
    children = parse_tree(native(path), literal=True)[1]
    return sum(max(0, len(row) - 2) for row in children.values())


def record(packet):
    root, r = packet
    key = r["case"] + "/" + r["candidate_id"]
    run = root / "runs" / key / "run"
    snapshots = [e for e in ledger(run) if e["event"] == "commit"][-5:]
    require([e["jobs"] for e in snapshots] == list(range(5)), key)
    witness = run / snapshots[3]["snapshot"] / "witness.pb"
    require(digest(witness) == snapshots[3]["witness_sha256"], "job-three pin")
    unresolved = decision(witness)
    data = []
    for i, (before, after) in enumerate(itertools.pairwise(snapshots), 1):
        (job,) = [
            e for e in ledger(run / after["snapshot"]) if e["event"] == "enrichment-job"
        ]
        work = after["producer_work"] - before["producer_work"]
        require(
            job["work"] == work
            and job["input_TOTAL"] == before["total"]
            and after["total"] == int(r[f"search{i}"]),
            key,
        )
        data.append(
            {
                "case": r["case"],
                "candidate_id": r["candidate_id"],
                "job": i,
                "kind": job["kind"],
                "stop": job["stop"],
                "work": work,
                "search_work": work
                + sum(after[k] - before[k] for k in ("chart_work", "membership_work")),
                "saved": before["total"] - after["total"],
                "unresolved": unresolved if i == 4 else "",
                "predict": int(unresolved > 0) if i == 4 else "",
            }
        )
    return data


def measure(base, dest, tag, workers, check):
    root = base / "actions/held"
    summary = read(root / "SUMMARY.json")
    path = root.with_suffix(".tsv")
    require(
        digest(path) == summary["table"]
        and digest(root / "choices.tsv") == summary["choices"],
        "ungraded",
    )
    with path.open() as f:
        packets = [(root, r) for r in csv.DictReader(f, delimiter="\t")]
    require(len(packets) == summary["rows"], "partial coverage")
    with ProcessPoolExecutor(max_workers=workers) as pool:
        data = [r for group in pool.map(record, packets, chunksize=8) for r in group]
    table(dest / (tag + ".tsv"), data, check)
    for i in range(1, 5):
        rows = [r for r in data if r["job"] == i]
        wins = [r for r in rows if r["saved"] > 0]
        print(
            tag,
            i,
            "strict",
            len(wins),
            "founders",
            len({r["case"] for r in wins}),
            "saved",
            sum(r["saved"] for r in rows),
            "producer",
            sum(r["work"] for r in rows),
            "search",
            sum(r["search_work"] for r in rows),
            "stops",
            Counter((r["kind"], r["stop"]) for r in rows),
        )
    for label in (0, 1):
        rows = [r for r in data if r["predict"] == label]
        print(
            tag,
            "prediction",
            label,
            "n",
            len(rows),
            "strict",
            sum(r["saved"] > 0 for r in rows),
            "producer",
            sum(r["work"] for r in rows),
            "search",
            sum(r["search_work"] for r in rows),
            "unresolved",
            Counter(r["unresolved"] for r in rows),
        )


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("archive", type=Path)
    parser.add_argument("--prior", type=Path, required=True)
    parser.add_argument("--cpus", required=True)
    op = parser.add_mutually_exclusive_group(required=True)
    for flag in ("calibrate", "grade", "check"):
        op.add_argument("--" + flag, action="store_true")
    args = parser.parse_args()
    base = args.archive.resolve()
    prior = args.prior.resolve()
    workers = len(affinity(args.cpus))
    dest = base / "actions/productivity"
    if args.calibrate:
        dest.mkdir()
    if args.calibrate or args.check:
        measure(prior, dest, "previous", workers, args.check)
    plan = {
        "rule": RULE,
        "prior": str(prior),
        "previous": digest(dest / "previous.tsv"),
        "script": digest(Path(__file__)),
    }
    if args.calibrate:
        write(dest / "PLAN.json", plan)
        return
    require(plan == read(dest / "PLAN.json"), "changed predictor")
    measure(base, dest, "fresh", workers, args.check)


if __name__ == "__main__":
    main()
