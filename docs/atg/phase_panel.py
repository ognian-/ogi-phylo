"""Measure all predeclared mixed trajectories once, with a common continuation."""

import argparse
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

import response_schedule
import response_work
from frontier_actions import digest, require, table
from geo_actions import affinity
from next_fresh import CASES
from survive_predict import ALL


def execute(q, cpus, check):
    base = q / "schedule/producer"
    base.mkdir(parents=True, exist_ok=True)
    plan = response_schedule.panel_plan(q, "producer")
    keys = sorted(case + "/" + name for case in CASES for name in ALL)
    require(sorted(plan["jobs"]) == keys, "changed menu")
    for path, code in plan["pins"].items():
        require(digest(Path(path)) == code, "changed pin " + path)
    response_schedule.save(
        base / "start.json",
        {
            str(f): digest(f)
            for f in (
                q / "fresh/actions/held/PLAN.json",
                q / "temporal/freeze.json",
                q / "spectral/freeze.json",
                q / "policy/freeze.json",
                q / "live/study.md",
                Path(__file__),
                Path(response_work.__file__),
                Path(response_schedule.__file__),
            )
        },
        check,
    )

    def lane(i):
        rows = {}
        for key in keys[i :: len(cpus)]:
            case, name = key.split("/")
            folder = base / "actions/held/runs" / key
            row = (
                response_work.readback(folder, plan, key)
                if check or folder.exists()
                else response_work.run(folder, plan, key, cpus[i])
            )
            rows[key] = {"case": case, "candidate_id": name, **row}
            if len(rows) % 24 == 0:
                print(i, len(rows), flush=True)
        return rows

    with ThreadPoolExecutor(max_workers=len(cpus)) as pool:
        results = {
            k: v for rows in pool.map(lane, range(len(cpus))) for k, v in rows.items()
        }
    path = base / "actions/held.tsv"
    table(path, [results[k] for k in keys], check=check or path.exists())
    print("producer", len(results), digest(path), flush=True)


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("archive", type=Path)
    cli.add_argument("--cpus", required=True)
    cli.add_argument("--check", action="store_true")
    args = cli.parse_args()
    execute(args.archive.resolve(), affinity(args.cpus), args.check)
