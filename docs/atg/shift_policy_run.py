"""Run four opt-in schedules from each frozen admission with matched seeds."""

import argparse
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

from frontier_actions import digest, read, require, write
from geo_actions import affinity
from shift_policy_plan import PLAN, seal
from shift_policy_prefix import dispatch
from survive_predict import read_rows

POS = {"advance": "0", "ordinary": "5", "delay": "7", "omit": "off"}


def installation(q):
    return q / "clock/install"


def admit(q, check):
    seal(q)
    base = q / "policy"
    roster = base / "roster.tsv"
    files = [
        roster,
        base / "plan.json",
        base / "prefix.json",
        q / "spectral/freeze.json",
        q / "panel/start.json",
        installation(q) / "bin/larch3",
        installation(q) / "share/larch3/larch3_joint_replay.py",
        Path(__file__).resolve(),
        Path(__file__).with_name("shift_policy_prefix.py").resolve(),
    ]
    lock = base / "launch.json"
    rec = {"positions": POS, "files": {str(p): digest(p) for p in files}}
    if not check and not lock.exists():
        write(lock, rec)
    require(read(lock) == rec, "intervention lock")
    rows = read_rows(roster)
    require(len(rows) == len({r["case"] for r in rows}) == 64, "incomplete roster")
    return rows


def purchase(q, row, arm, cpu, check):
    root = q / "policy/runs" / row["case"] / arm
    return dispatch(
        root,
        installation(q),
        row,
        cpu,
        check,
        ["--paths-after", POS[arm]],
        PLAN["settings"]["rounds"],
    )


def execute(q, cpus, check):
    roster = admit(q, check)
    tasks = [(r, m) for r in roster for m in POS]

    def lane(i):
        done = 0
        for row, arm in tasks[i :: len(cpus)]:
            purchase(q, row, arm, cpus[i], check)
            done += 1
            if done % 12 == 0:
                print(i, done, flush=True)
        return done

    with ThreadPoolExecutor(max_workers=len(cpus)) as pool:
        count = sum(pool.map(lane, range(len(cpus))))
    require(count == len(tasks), "incomplete dispatch")
    print(count, flush=True)


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("archive", type=Path)
    cli.add_argument("--cpus", required=True)
    cli.add_argument("--check", action="store_true")
    args = cli.parse_args()
    execute(args.archive.resolve(), affinity(args.cpus), args.check)
