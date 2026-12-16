"""Fresh replication with the same held prefix protocol on seed 7719315."""

import argparse
from pathlib import Path
from unittest.mock import patch

import diverge_actions
import response_fresh
import response_work
import shift_panel
from construct_panel_donors import lanes, seal
from frontier_actions import digest, read, require, table, write
from geo_actions import affinity
from next_fresh import CASES

SEED = 7719315


def make(job):
    response_fresh.geo.gen.SEED = SEED
    return response_fresh.geo.gen.make(job)


def prepare(q, workers):
    prior = q.parent / "panel/fresh"
    old = read(prior / "actions/held/PLAN.json")
    earlier = read(prior / "actions/held/founders.json")
    roots = [Path(key) for key in old["prior"]] + [prior]
    sizes = tuple(len(earlier["previous"][str(r)]) for r in roots[:-1]) + (len(CASES),)
    require(sum(sizes) == 1856 and old["seed"] == shift_panel.SEED, "wrong predecessor")
    fresh = q / "panel/fresh"
    with patch.multiple(response_fresh.geo, CASES=CASES, make=make):
        response_fresh.geo.generate(fresh, workers)
    folder = fresh / "actions/held"
    folder.mkdir(parents=True)
    with patch.multiple(
        diverge_actions, CASES=CASES, SEED=SEED, PRIOR=sizes, BRANCHES=12 * len(CASES)
    ):
        write(folder / "founders.json", diverge_actions.roster(fresh, roots))
        plan = diverge_actions.design(fresh, roots, Path(old["install"]))
    plan["settings"] = old["settings"]
    plan["jobs"] = {key: plan["jobs"][key] for key in old["jobs"]}
    for path in (Path(__file__), prior / "actions/held/PLAN.json"):
        plan["pins"][str(path)] = digest(path)
    write(folder / "PLAN.json", plan)


def main(q, cpus, check):
    root = q / "panel"
    planfile = root / "fresh/actions/held/PLAN.json"
    files = [
        q / "policy/plan.json",
        q / "utility/plan.json",
        Path(__file__),
        Path(shift_panel.__file__),
        Path(response_work.__file__),
    ]
    root.mkdir(exist_ok=True)
    seal(root / "registration.json", files, check)
    if not check and not planfile.exists():
        prepare(q, len(cpus))
    plan = read(planfile)
    with patch.object(shift_panel, "SEED", SEED):
        shift_panel.validate(plan)
    seal(root / "start.json", [planfile, *files, root / "registration.json"], check)
    rows = lanes(
        CASES, cpus, lambda case, cpu: shift_panel.acquire(root, plan, case, cpu, check)
    )
    path = root / "snapshots.tsv"
    table(path, rows, check=check or path.exists())
    print(path, len(rows), digest(path))


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("archive", type=Path)
    cli.add_argument("--cpus", required=True)
    cli.add_argument("--check", action="store_true")
    args = cli.parse_args()
    main(args.archive.resolve(), affinity(args.cpus), args.check)
