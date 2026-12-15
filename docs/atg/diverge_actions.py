"""E4.1 and E4.2 matched action panel.

Generate all 240 founders and execute all twelve choices with --launch. The
blinded launch records native runs and independent replays. Only the separate
--grade and --check commands consume outcomes, after the forecast lock.
"""

import argparse
import os
import shutil
from pathlib import Path
from unittest.mock import patch

import flow_actions_grade as previous
import geo_actions as geo
from frontier_actions import digest, require, write

SEED = 7719306
CASES = [f"test-{n:03d}" for n in range(240)]
BRANCHES = 12 * len(CASES)
PRIOR = (144, 60, 60, 120, 600)


def make(job):
    geo.gen.SEED = SEED
    return geo.gen.make(job)


def roster(base, prior):
    def manifest(root, n):
        files = sorted((root / "physical/inputs").glob("*/0.pb"))
        names = {p.parent.name: geo.observations(p) for p in files}
        require(len(names) == n, "incomplete roster")
        return names

    earlier = {str(p): manifest(p, n) for p, n in zip(prior, PRIOR, strict=True)}
    fresh = manifest(base, len(CASES))
    old = {x for items in earlier.values() for x in items.values()}
    require(
        set(fresh) == set(CASES)
        and len(old) == sum(PRIOR)
        and len(set(fresh.values())) == len(CASES)
        and old.isdisjoint(fresh.values()),
        "repeated founder",
    )
    return {"seed": SEED, "previous": earlier, "fresh": fresh}


def design(base, prior, install):
    with (
        patch.object(geo, "SEED", SEED),
        patch.object(geo.gen, "SEED", SEED),
        patch.dict(geo.ra.SIZES, held=len(CASES)),
    ):
        plan = geo.design(base, prior, install)
    require(len(plan["jobs"]) == BRANCHES and plan["seed"] == SEED, "slate mismatch")
    script = Path(__file__).resolve()
    for path in (script, Path(previous.__file__), Path(previous.audit.__file__)):
        plan["pins"][str(path.resolve())] = digest(path)
    plan["driver"] = digest(script)
    return plan


def launch(base, prior, install, cpus):
    with patch.object(geo, "CASES", CASES), patch.object(geo, "make", make):
        geo.generate(base, len(cpus))
    folder = base / "actions/held"
    folder.mkdir(parents=True)
    write(folder / "founders.json", roster(base, prior))
    plan = design(base, prior, install)
    shutil.copyfile(Path(__file__), folder / "driver.py")
    write(folder / "PLAN.json", plan)
    print("plan", digest(folder / "PLAN.json"), flush=True)
    geo.ra.run(folder, plan, cpus)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("archive", type=Path)
    parser.add_argument(
        "--prior",
        type=Path,
        nargs=len(PRIOR),
        metavar=("REALIZE", "SURVIVE", "GEO", "FLOW", "CONFIRM"),
    )
    parser.add_argument("--install", type=Path)
    parser.add_argument("--cpus", default=str(min(os.sched_getaffinity(0))))
    op = parser.add_mutually_exclusive_group(required=True)
    for name in ("launch", "grade", "check"):
        op.add_argument("--" + name, action="store_true")
    args = parser.parse_args()
    base = args.archive.resolve()
    cpus = geo.affinity(args.cpus)
    if args.launch:
        require(args.prior and args.install, "need --prior and --install")
        launch(base, [p.resolve() for p in args.prior], args.install.resolve(), cpus)
        return
    # E4.1 changes only the roster and its checksums. Retain the previous
    # native schedule, physical checks, replay reconciliation and TSV schema.
    with patch.multiple(
        previous, CASES=CASES, BRANCHES=BRANCHES, roster=roster, design=design
    ):
        previous.analyze(base, len(cpus), args.check)


if __name__ == "__main__":
    main()
