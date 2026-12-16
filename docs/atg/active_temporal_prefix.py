"""Generate fresh founders on the same prefix recipe as seed 7719317."""

import argparse
from pathlib import Path
from unittest.mock import patch

import diverge_actions
import reach_panel as prior
import response_fresh
from frontier_actions import digest, read, require, write
from geo_actions import affinity
from next_fresh import CASES

SEED = 7719319
OLD = "atg-memory.Vqv2L2c4"


def make(job):
    response_fresh.geo.gen.SEED = SEED
    return response_fresh.geo.gen.make(job)


def prepare(q, workers):
    previous = q.parent / OLD
    source = previous / "panel/fresh"
    old = read(source / "actions/held/PLAN.json")
    earlier = read(source / "actions/held/founders.json")
    roots = [Path(key) for key in old["prior"]] + [source]
    sizes = tuple(len(earlier["previous"][str(r)]) for r in roots[:-1]) + (len(CASES),)
    require(sum(sizes) == 2112 and old["seed"] == SEED - 1, "previous cohort")
    fresh = q / "panel/fresh"
    with patch.multiple(response_fresh.geo, CASES=CASES, make=make):
        response_fresh.geo.generate(fresh, workers)
    folder = fresh / "actions/held"
    folder.mkdir(parents=True)
    with patch.multiple(
        diverge_actions, CASES=CASES, SEED=SEED, PRIOR=sizes, BRANCHES=12 * len(CASES)
    ):
        write(folder / "founders.json", diverge_actions.roster(fresh, roots))
        plan = diverge_actions.design(fresh, roots, previous / "release/install")
    plan["settings"] = old["settings"]
    plan["jobs"] = {k: plan["jobs"][k] for k in old["jobs"]}
    for path in (Path(__file__), source / "actions/held/PLAN.json"):
        plan["pins"][str(path)] = digest(path)
    write(folder / "PLAN.json", plan)


def main(q, cpus, check):
    def registered(path, _, flag):
        require(
            path == q / "panel/plan.json" and path.exists() and flag == check,
            "registration",
        )

    seal = prior.seal

    def initial(path, files, flag):
        seal(
            path,
            [Path(__file__) if f == q / "spectral/plan.json" else f for f in files],
            flag,
        )

    with patch.multiple(
        prior,
        seal=initial,
        SEED=SEED,
        PREDECESSOR=OLD,
        install=lambda _: q.parent / OLD / "release/install",
        prepare=prepare,
        save=registered,
    ):
        prior.main(q, cpus, check)


if __name__ == "__main__":
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("q", type=Path)
    p.add_argument("--cpus", default="14,15")
    p.add_argument("--check", action="store_true")
    a = p.parse_args()
    main(a.q.resolve(), affinity(a.cpus), a.check)
