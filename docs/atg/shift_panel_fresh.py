"""Disjoint founders for a delayed enrichment experiment."""

import argparse
from pathlib import Path
from unittest.mock import patch

import diverge_actions
import next_fresh as trial
import response_fresh
from frontier_actions import digest, write

SEED = 7719314


def make(job):
    response_fresh.geo.gen.SEED = SEED
    return response_fresh.geo.gen.make(job)


def prepare(q, workers):
    old = q.parent / "atg-native-adapt.VO62Qkr5"
    last = q.parent / "atg-directed.LnrCh2No"
    recent = q.parent / "atg-construct.Ds7nvgQZ"
    base = q / "panel/fresh"
    with patch.multiple(response_fresh.geo, CASES=trial.CASES, make=make):
        response_fresh.geo.generate(base, workers)
    prior = [q.parent / folder for folder in trial.PRIOR] + [
        old / "fresh",
        old / "confirm/fresh",
        last / "fresh",
        recent / "fresh",
    ]
    folder = base / "actions/held"
    folder.mkdir(parents=True)
    with patch.multiple(
        diverge_actions,
        CASES=trial.CASES,
        SEED=SEED,
        PRIOR=(*diverge_actions.PRIOR, 240, 120, 96, 96, 64, 64, 64, 64),
        BRANCHES=12 * len(trial.CASES),
    ):
        write(folder / "founders.json", diverge_actions.roster(base, prior))
        plan = diverge_actions.design(base, prior, recent / "sparse/install")
    plan["jobs"] = {
        key: plan["jobs"][key] for key in (c + "/hold" for c in trial.CASES)
    }
    plan["settings"] = list(plan["settings"])
    for name in ("--slice-jobs", "--rounds"):
        plan["settings"][plan["settings"].index(name) + 1] = "2"
    path = folder / "PLAN.json"
    for driver in (__file__, trial.__file__):
        script = Path(driver).resolve()
        plan["pins"][str(script)] = digest(script)
    write(path, plan)
    print("prospective plan", digest(path))


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("archive", type=Path)
    cli.add_argument("--workers", type=int, default=3)
    args = cli.parse_args()
    prepare(args.archive.resolve(), args.workers)
