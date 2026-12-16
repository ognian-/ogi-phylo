"""Fresh prefix menus, disjoint from all earlier response trials."""

import argparse
from pathlib import Path
from unittest.mock import patch

import diverge_actions
import response_fresh
from frontier_actions import digest, write

SEED = 7719310
CASES = [f"test-{n:03d}" for n in range(64)]
HISTORY = "atg-response.ipIBLdJA"
PRIOR = (
    *response_fresh.PRIOR,
    HISTORY + "/fresh",
    HISTORY + "/portfolio",
    "atg-adapt.WyorJsxv/fresh",
)


def make(job):
    response_fresh.geo.gen.SEED = SEED
    return response_fresh.geo.gen.make(job)


def prepare(archive, workers):
    base = archive / "fresh"
    with patch.multiple(response_fresh.geo, CASES=CASES, make=make):
        response_fresh.geo.generate(base, workers)
    prior = [archive.parent / folder for folder in PRIOR]
    folder = base / "actions/held"
    folder.mkdir(parents=True)
    with patch.multiple(
        diverge_actions,
        CASES=CASES,
        SEED=SEED,
        PRIOR=(*diverge_actions.PRIOR, 240, 120, 96, 96),
        BRANCHES=12 * len(CASES),
    ):
        write(folder / "founders.json", diverge_actions.roster(base, prior))
        plan = diverge_actions.design(base, prior, prior[1] / "final/install")
    path = folder / "PLAN.json"
    driver = Path(__file__).resolve()
    plan["pins"][str(driver)] = digest(driver)
    write(path, plan)
    print("final plan", digest(path))


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("archive", type=Path)
    cli.add_argument("--workers", type=int, default=3)
    args = cli.parse_args()
    prepare(args.archive.resolve(), args.workers)
