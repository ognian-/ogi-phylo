"""Freeze the four-job study and collect the reference eight-job trajectory."""

import argparse
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

import response_schedule
import response_work
from construct_panel_fresh import SEED
from frontier_actions import digest, require, table
from geo_actions import affinity
from next_fresh import CASES
from survive_predict import ALL

STUDY = {
    "seed": SEED,
    "scope": "64 founders with 12 physical alternatives each. Same previous installed binary and four two-job slices as the prior study. Keep all observations.",
    "preparation": "Take the actual committed witness after job four and select one representative per founder and ordered rooted named shape, using lexical action order. Reproduce snapshot identity in each restart. No suffix prices are selection features.",
    "arms": "Ordered eligible, best successor among tied initial gains, and wide two-step improving NNI. For single ternaries use unchanged, resolve-first and direct exchange. Keep skipped arms. If no single ternary occurs, add the earlier two ternary founders as a separate diagnostic.",
    "admission": "At most one constructive donor per arm. Restart at job four with no additional search rounds. Per branch use 12 million proof and 120 million verification work, plus an independent replay. Preserve original proof history.",
    "primary": "Signed reduction in sum of founder minima, ordered versus lookahead on binary representatives. Resample whole founders 5000 times (seed 7719313), percentile 95 percent interval. Retain all comparisons including ties.",
    "secondary": "Wide versus ordered, donor-only versus chart gain, charged work, ternary controls, and new better-than-menu scores relative to all twelve checked job-eight references. Historical diagnostics excluded from new panel totals.",
}


def execute(q, cpus, check):
    base = q / "schedule/producer"
    base.mkdir(parents=True, exist_ok=True)
    plan = response_schedule.panel_plan(q, "producer")
    keys = sorted(case + "/" + name for case in CASES for name in ALL)
    require(sorted(plan["jobs"]) == keys, "changed menu")
    for path, code in plan["pins"].items():
        require(digest(Path(path)) == code, "changed pin " + path)
    (q / "panel").mkdir(exist_ok=True)
    response_schedule.save(q / "panel/plan.json", STUDY, check)
    response_schedule.save(
        base / "start.json",
        {
            str(f): digest(f)
            for f in (
                q / "fresh/actions/held/PLAN.json",
                q / "panel/plan.json",
                q / "spectral/plan.json",
                q / "policy/freeze.json",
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
