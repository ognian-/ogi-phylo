"""Fresh-interpreter cost of scoring one intervention, including import, cold model and physical reads."""

import argparse
import json
import resource
import subprocess
import sys
from pathlib import Path
from time import perf_counter_ns

from alternatives_rights import read_rows
from frontier_actions import require, table
from horizons_race_lock import cases, vote
from stitches_rights import fee


def measured(root, i):
    before = resource.getrusage(resource.RUSAGE_CHILDREN)
    tic = perf_counter_ns()
    run = subprocess.run(
        [sys.executable, "-B", __file__, str(root), "--one", str(i)],
        capture_output=True,
        text=True,
        check=True,
    )
    wall = perf_counter_ns() - tic
    after = resource.getrusage(resource.RUSAGE_CHILDREN)
    cpu = int(
        1e9 * (after.ru_utime + after.ru_stime - before.ru_utime - before.ru_stime)
    )
    return {
        **json.loads(run.stdout),
        "process_ns": cpu,
        "process_work": fee(cpu),
        "process_wall_ns": wall,
    }


def validate(root, rows):
    data = read_rows(root / "race/votes.tsv")
    for p, i in zip(rows, INDEX, strict=True):
        q = data[i]
        require(
            all(
                q[k] == str(p[k])
                for k in ("period", "group", "case", "first", "margin")
            ),
            "cold vote mismatch",
        )
        require(
            int(p["peak_kib"]) > 0
            and fee(int(p["process_ns"])) == int(p["process_work"]),
            "invalid tariff",
        )


INDEX = (0, 1, 64, 65, 80, 81, 144, 145)
if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("h", type=Path)
    cli.add_argument("--one", type=int)
    cli.add_argument("--check", action="store_true")
    args = cli.parse_args()
    root = args.h.resolve()
    target = root / "race/cold.tsv"
    if args.one is not None:
        _, forecasts, _, _, timing = vote(list(cases(root))[args.one])
        v = next(r for r in forecasts if r["method"] == "directed")
        print(json.dumps({**timing, "first": v["first"], "margin": v["margin"]}))
    else:
        if not args.check and not target.exists():
            records = [measured(root, i) for i in INDEX]
            validate(root, records)
            table(target, records)
        validate(root, read_rows(target))
        print("verified cold measurements", len(INDEX))
