"""Audit saved profile replays with the independent sparse tree scorer.

Run after d2_profiles.py, reusing its pinned binary for a storage-pressure control.

    python3 -B docs/atg/d2_profiles_check.py /tmp/epochs --cpu 10
"""

import argparse
import csv
import json
import os
import sys
from pathlib import Path

from d2_profiles import ARMS, ROOT, compare, require, run, sha, summarize, write_table


def verify(args, jobs, folder):
    sys.path.insert(0, str(ROOT / "tests" / "topology_certify"))
    from replay import Work, literal_pin, native, parse_tree, sparse_score

    scores = {}
    rows = []
    for job in jobs:
        case = job["case"]
        prefix = folder / case / "0-direct" / str(job["generation"])
        trace = prefix.with_suffix(".json")
        binary = prefix.with_suffix(".pb")
        data = json.loads(trace.read_text())
        if job["generation"] == 0:
            input_graph = native(args.archive / job["witness"])
            reference = (input_graph.reference_id, input_graph.reference)
            tips = parse_tree(input_graph, literal=True)[0]
            key = data["observations_sha256"]
            del input_graph
        require(data["observations_sha256"] == key, "changed basis within case")
        digest = sha(binary)
        if digest not in scores:
            g = native(binary)
            tree = parse_tree(g, literal=True)
            require(
                (g.reference_id, g.reference) == reference and tree[0] == tips,
                "observations changed",
            )
            score, _ = sparse_score(g, tree, Work(120_000_000_000))
            require(score == tree[-2], "literal exceeds its topology minimum")
            scores[digest] = (key, score, tree[-1], literal_pin(g, tree))
            del tree, g
        checked = data["checked_trial"]
        require(
            scores[digest]
            == (key, checked["total"], checked["ua"], checked["literal_sha256"]),
            "stale price",
        )
        rows.append(
            {
                "case": case,
                "generation": job["generation"],
                "sha256": digest,
                "total": checked["total"],
                "ua": checked["ua"],
            }
        )
        print(case, job["generation"], len(scores), flush=True)
    write_table(args.out / "scores.tsv", rows)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("folder", type=Path)
    parser.add_argument(
        "--archive", type=Path, default=ROOT.parent / "ogi-phylo-results"
    )
    parser.add_argument("--cpu", type=int, default=min(os.sched_getaffinity(0)))
    args = parser.parse_args()
    folder = args.folder.resolve()
    os.sched_setaffinity(0, {args.cpu})
    args.out = folder / "audit"
    args.out.mkdir()
    with (folder / "inputs.tsv").open() as f:
        jobs = list(csv.DictReader(f, delimiter="\t"))
    for job in jobs:
        for field in ("generation", "input_total", "input_ua"):
            job[field] = int(job[field])
    verify(args, jobs, folder)
    d1 = [j for j in jobs if j["case"] == "d1"]
    if len(d1) < 3:
        return
    args.exe = folder / "profile_replay"
    require(
        sha(args.exe) == json.loads((folder / "build.json").read_text())["driver_sha"],
        "unbound binary",
    )
    first = folder / "d1" / "0-direct" / "0.json"
    args.trials = json.loads(first.read_text())["bundles"]["trial_cap"]
    # On the frozen 16-layout d1 panel, this fits generation zero but
    # runs out of storage while extending it at generation one.
    if args.trials != 16:
        return
    args.bank_mib = 5
    rows = run(
        args,
        args.cpu,
        "pressure",
        "persistent",
        0,
        [(j, 10_000_000_000) for j in d1[:3]],
    )
    for row in rows:
        path = first.parent / str(row["generation"])
        expected = compare(path.with_suffix(".json"), row, path.with_suffix(".pb"))
        require(
            all(row[k] == v for k, v in expected.items()), "storage changed results"
        )
    require(
        rows[0]["bank_live"] and not rows[0]["bank_fallbacks"],
        "generation zero did not fit",
    )
    require(
        rows[1]["persistent_hits"]
        and rows[1]["persistent_resets"]
        and rows[1]["bank_fallbacks"],
        "missing pressure transition",
    )
    write_table(args.out / "pressure.tsv", rows)
    # Keep one observed transition of each kind per case. The first
    # layout is the existing single-connector construction. This control
    # measures how expensive cross-call matching is without menu reuse.
    args.trials = 1
    args.bank_mib = 64
    args.out = args.out / "one"
    singles = []
    for case in ("d1", "d4"):
        sample = [
            (job, 10_000_000_000)
            for job in jobs
            if job["case"] == case and job["generation"] <= 2
        ]
        if not sample:
            continue
        for arm in (*ARMS, "check"):
            singles.extend(run(args, args.cpu, case, arm, 0, sample))
    require(all(row["trials"] == 1 for row in singles), "expected single prices")
    write_table(args.out / "runs.tsv", singles)
    write_table(args.out / "summary.tsv", summarize(singles))


if __name__ == "__main__":
    main()
