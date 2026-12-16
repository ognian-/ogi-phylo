"""Fresh confirmation panel using the new public producer."""

import argparse
from pathlib import Path
from unittest.mock import patch

import diverge_actions
import next_fresh as trial
import response_fresh
from frontier_actions import digest, write

SEED = 7719311


def make(job):
    response_fresh.geo.gen.SEED = SEED
    return response_fresh.geo.gen.make(job)


def prepare(q, workers):
    base = q / "confirm/fresh"
    with patch.multiple(response_fresh.geo, CASES=trial.CASES, make=make):
        response_fresh.geo.generate(base, workers)
    prior = [q.parent / folder for folder in trial.PRIOR] + [q / "fresh"]
    folder = base / "actions/held"
    folder.mkdir(parents=True)
    with patch.multiple(
        diverge_actions,
        CASES=trial.CASES,
        SEED=SEED,
        PRIOR=(*diverge_actions.PRIOR, 240, 120, 96, 96, 64),
        BRANCHES=12 * len(trial.CASES),
    ):
        write(folder / "founders.json", diverge_actions.roster(base, prior))
        plan = diverge_actions.design(base, prior, q / "final/install")
    path = folder / "PLAN.json"
    for driver in (__file__, trial.__file__):
        script = Path(driver).resolve()
        plan["pins"][str(script)] = digest(script)
    write(path, plan)
    print("confirmation plan", digest(path))


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("archive", type=Path)
    cli.add_argument("--workers", type=int, default=3)
    args = cli.parse_args()
    prepare(args.archive.resolve(), args.workers)
