"""Replicate ordinary, one million and five million immediate paths on an unseen cohort."""

import argparse
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

from frontier_actions import digest, ledger, read, require, table, write
from geo_actions import affinity
from shift_confirm_plan import PLAN, seal
from shift_policy_audit import inspect
from shift_policy_prefix import dispatch
from shift_policy_run import installation
from shift_policy_terminal import certify
from survive_predict import read_rows


def launch(q, check):
    seal(q)
    root = q / "policy"
    roster = root / "roster.tsv"
    binary = installation(q.parent)
    files = [
        root / "plan.json",
        root / "prefix.json",
        roster,
        q / "panel/start.json",
        q / "utility/freeze.json",
        binary / "bin/larch3",
        binary / "share/larch3/larch3_joint_replay.py",
        Path(__file__).resolve(),
    ]
    files.extend(
        Path(__file__).with_name(k).resolve()
        for k in (
            "shift_policy_audit.py",
            "shift_policy_terminal.py",
            "shift_policy_prefix.py",
            "shift_policy_plan.py",
            "shift_policy_run.py",
        )
    )
    lock = root / "launch.json"
    rec = {"files": {str(p): digest(p) for p in files}, "schedules": PLAN["schedules"]}
    if not check and not lock.exists():
        write(lock, rec)
    require(read(lock) == rec, "changed validation launch")
    rows = read_rows(roster)
    require(
        len(rows) == len({r["case"] for r in rows}) == PLAN["n"], "incomplete panel"
    )
    return rows


def limits(jobs, cap, receipt):
    paths = [j for j in jobs if j["kind"] == "paths"]
    require(
        len(paths) == receipt["paths"]
        and sum(j["work"] for j in paths) == receipt["paths_work"],
        "unreconciled paths",
    )
    peak = max((j["work"] for j in paths), default=0)
    require(peak <= cap, "path overshoot")
    return {
        "path_cap": cap,
        "peak_path_work": peak,
        "overshoot": sum(j["work"] > cap for j in paths),
        "verified_paths": sum(j["verified"] for j in paths),
        "strict_stops": sum(j["stop"] == "found_strict_local_quote" for j in paths),
        "work_stops": sum(j["stop"] in ("repair_work_cap", "work_cap") for j in paths),
        "verified_at_limit": sum(
            j["verified"] and j["stop"] in ("repair_work_cap", "work_cap")
            for j in paths
        ),
        "stops": ",".join(j["stop"] for j in paths),
    }


def run(q, row, arm, cpu, check):
    position, cap = PLAN["schedules"][arm]
    root = q / "policy/runs" / row["case"] / arm
    calls = dispatch(
        root,
        installation(q.parent),
        row,
        cpu,
        check,
        ["--paths-after", str(position), "--path-work", str(cap)],
        4,
    )
    receipt = inspect(root, row, "ordinary" if position == 5 else "advance", calls)
    jobs = [
        j
        for p in sorted((root / "run").glob("search-*"))
        for j in ledger(p)
        if j["event"] == "enrichment-job"
    ]
    stats = limits(jobs, cap, receipt)
    result = certify(q.parent, root, row, receipt, check)
    return {
        **result,
        "method": arm,
        **stats,
        "acquisition_work": row["acquisition_work"],
        "wide_work": row["work"],
        "all_work": int(row["acquisition_work"])
        + int(row["work"])
        + int(result["work"]),
    }


def execute(q, cpus, check):
    tasks = [(r, m) for r in launch(q, check) for m in PLAN["schedules"]]

    def lane(i):
        rows = []
        for r, m in tasks[i :: len(cpus)]:
            rows.append(run(q, r, m, cpus[i], check))
            if len(rows) % 8 == 0:
                print(i, len(rows), flush=True)
        return rows

    with ThreadPoolExecutor(max_workers=len(cpus)) as pool:
        out = [r for group in pool.map(lane, range(len(cpus))) for r in group]
    out.sort(key=lambda r: (r["case"], r["method"]))
    path = q / "policy/history.tsv"
    table(path, out, check=check or path.exists())
    print(len(out), digest(path), flush=True)


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("archive", type=Path)
    cli.add_argument("--cpus", required=True)
    cli.add_argument("--check", action="store_true")
    args = cli.parse_args()
    execute(args.archive.resolve(), affinity(args.cpus), args.check)
