"""Generate prefix menus and sealed inputs for a prospective response study."""

import argparse
from pathlib import Path
from unittest.mock import patch

import diverge_actions as earlier
import geo_actions as geo
from frontier_actions import digest, write

PRIOR = (
    "atg-realize.tKbsBRi2",
    "atg-survive.CYM2Q0qV",
    "atg-geometry.ymScrxGV/fresh",
    "atg-flow.32u9r9gL/fresh",
    "atg-flow.32u9r9gL/confirm",
    "atg-diverge.J37CS3H5/fresh",
)
SEED = 7719307
CASES = [f"test-{n:03d}" for n in range(120)]


def make(job):
    geo.gen.SEED = SEED
    return geo.gen.make(job)


def generate(root, workers):
    base = root / "fresh"
    with patch.object(geo, "CASES", CASES), patch.object(geo, "make", make):
        geo.generate(base, workers)
    prior = [root.parent / p for p in PRIOR]
    install = prior[1] / "final/install"
    folder = base / "actions/held"
    folder.mkdir(parents=True)
    with patch.multiple(
        earlier,
        CASES=CASES,
        SEED=SEED,
        PRIOR=(*earlier.PRIOR, 240),
        BRANCHES=12 * len(CASES),
    ):
        write(folder / "founders.json", earlier.roster(base, prior))
        plan = earlier.design(base, prior, install)
    source = Path(__file__).resolve()
    plan["pins"][str(source)] = digest(source)
    write(folder / "PLAN.json", plan)
    print("plan", digest(folder / "PLAN.json"), flush=True)


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("archive", type=Path)
    cli.add_argument("--workers", type=int, default=4)
    args = cli.parse_args()
    generate(args.archive.resolve(), args.workers)
