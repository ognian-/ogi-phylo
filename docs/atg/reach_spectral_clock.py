"""Exploratory paired timing intervention on selected neutral continuations."""

import argparse
from pathlib import Path
from unittest.mock import patch

import reach_panel_audit as audit
import reach_panel_runs as runs
from construct_panel_donors import lanes, seal
from frontier_actions import read, require, table
from geo_actions import affinity
from geo_panel import require_pins
from shift_policy_audit import check_clock
from shift_policy_prefix import dispatch
from survive_predict import read_rows

RULES = ("price", "direct", "spectral", "hindsight")


def run_early(root, install, spec, cpu, check, extra, rounds):
    require(extra[:2] == ["--paths-after", "5"], "unknown setting")
    return dispatch(
        root,
        install,
        spec,
        cpu,
        check,
        ["--paths-after", "0", "--path-work", "5000000", *extra[2:]],
        rounds,
    )


def early_clock(arm, jobs):
    require(arm == "ordinary" and jobs[0]["kind"] == "paths", "first job")
    check_clock("advance", jobs)


def main(q, cpus, check):
    root = q / "spectral/clock"
    if not check:
        root.mkdir(exist_ok=True)
    grade = q / "spectral/grade"
    meta = read(grade / "check.json")
    require_pins(grade, meta["inputs"])
    require_pins(grade, meta["files"])
    choices = read_rows(grade / "choices.tsv")
    keep = {
        (r["case"], r["choice"])
        for r in choices
        if r["horizon"] == "search4" and r["model"] in RULES
    }
    inputs = [
        grade / "check.json",
        q / "panel/launch.json",
        Path(__file__),
        Path(audit.__file__),
        Path(runs.__file__),
        Path(__file__).with_name("shift_policy_audit.py"),
    ]
    tasks = [(s, r) for s, r in runs.jobs(q, True) if (s["case"], r["parent"]) in keep]
    require(
        len(tasks) == len(keep) and len({c for c, a in keep}) == 64, "incomplete menu"
    )
    seal(root / "lock.json", inputs, check or (root / "lock.json").exists())
    print("locked", len(tasks), flush=True)
    hold = {r["case"]: r for r in read_rows(q / "panel/snapshots.tsv")}

    def action(task, cpu):
        spec, row = task
        case = spec["case"]
        call = runs.purchase(q, task, cpu, check, base=root / "branches")
        folder = root / "branches" / case / row["parent"]
        return audit.inspect((folder, spec, hold[case], row, call))

    with (
        patch.object(runs, "dispatch", run_early),
        patch.object(audit, "check_clock", early_clock),
    ):
        rows = lanes(tasks, cpus, action)
    table(root / "history.tsv", rows, check=check or (root / "history.tsv").exists())
    print(len(rows), sum(int(r["work"]) for r in rows))


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("archive", type=Path)
    cli.add_argument("--check", action="store_true")
    cli.add_argument("--cpus", required=True)
    args = cli.parse_args()
    main(args.archive.resolve(), affinity(args.cpus), args.check)
