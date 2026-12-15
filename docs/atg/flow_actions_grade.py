"""Grade the complete E3–E4 four-job replicate after the model seal.

Reuse the E0 branch checks, including independent reconstruction of physical
prices, proofs, SHA-256 commitments, job schedules and cumulative counters.
A complete decision table must be locked before any branch result is read.
"""

import argparse
import json
import os
from concurrent.futures import ProcessPoolExecutor
from pathlib import Path
from unittest.mock import patch

import geo_actions_grade as audit
from flow_actions import BRANCHES, CASES, design, roster
from frontier_actions import digest, read, require, table, write
from geo_actions import SETTINGS, affinity

SUMS = (
    "proofs",
    "attempts",
    "searches",
    "donors",
    "accepted",
    "installed",
    "next_accepted",
    "work",
)


def analyze(base, workers, check):
    out = base / "actions"
    folder = out / "held"
    plan = read(folder / "PLAN.json")
    with patch.object(audit, "CASES", CASES):
        choices = audit.pin_choices(base, folder, plan, check)
    prior = list(map(Path, plan["prior"]))
    require(roster(base, prior) == read(folder / "founders.json"), "roster mismatch")
    require(
        json.loads(json.dumps(design(base, prior, Path(plan["install"])))) == plan,
        "input pin",
    )
    require(
        digest(folder / "driver.py") == plan["driver"] and plan["settings"] == SETTINGS,
        "driver pin",
    )
    pin = digest(folder / "PLAN.json")
    audit.fields(
        read(folder / "SEALED.json"),
        {"plan": pin, "attempted": BRANCHES, "failed": 0},
        "incomplete execution",
    )
    with ProcessPoolExecutor(max_workers=workers) as pool:
        rows = list(
            pool.map(audit.grade, audit.packets(base, folder, plan), chunksize=4)
        )
    starts = {}
    for row in rows:
        require(
            row["prefix_sha"] == starts.setdefault(row["case"], row["prefix_sha"]),
            "different prefixes",
        )
    require(set(starts) == set(CASES) and len(rows) == BRANCHES, "partial coverage")
    with patch.object(audit, "CASES", CASES):
        comparisons = audit.pairs(rows)
    table(out / "held.tsv", rows, check)
    audit.search(folder, check)
    table(out / "pairs.tsv", comparisons, check)
    summary = {
        "rows": len(rows),
        "founders": len(starts),
        "errors": 0,
        "plan": pin,
        "choices": choices,
        "table": digest(out / "held.tsv"),
        "search": digest(out / "search.tsv"),
        "pairs": digest(out / "pairs.tsv"),
        "sums": {k: sum(r[k] for r in rows) for k in SUMS},
    }
    if check:
        require(summary == read(folder / "SUMMARY.json"), "changed grades")
    else:
        write(folder / "SUMMARY.json", summary)
    print(summary)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("archive", type=Path)
    parser.add_argument("--cpus", default=str(min(os.sched_getaffinity(0))))
    op = parser.add_mutually_exclusive_group(required=True)
    op.add_argument("--grade", action="store_true")
    op.add_argument("--check", action="store_true")
    args = parser.parse_args()
    analyze(args.archive.resolve(), len(affinity(args.cpus)), args.check)


if __name__ == "__main__":
    main()
