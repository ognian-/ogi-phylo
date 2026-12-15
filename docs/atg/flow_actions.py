"""Generate and execute the locked E3–E4 four-job donor slate.

All twelve actions run independent of the forecast. This stage leaves the
native branch endpoints and replay receipts unopened for flow_actions_grade.
"""

import argparse
import os
import shutil
from pathlib import Path
from unittest.mock import patch

import geo_actions as geo
from frontier_actions import digest, require, write

SEED = 7719304
CASES = [f"test-{i:03d}" for i in range(120)]
BRANCHES = 12 * len(CASES)


def make(job):
    # Workers spawned by a fresh interpreter must use the new seed too.
    geo.gen.SEED = SEED
    return geo.gen.make(job)


def roster(base, prior):
    def manifest(root, n):
        files = sorted((root / "physical/inputs").glob("*/0.pb"))
        names = {p.parent.name: geo.observations(p) for p in files}
        require(len(names) == n, "incomplete roster")
        return names

    earlier = {
        str(p): manifest(p, n) for p, n in zip(prior, (144, 60, 60), strict=True)
    }
    fresh = manifest(base, len(CASES))
    old = {x for items in earlier.values() for x in items.values()}
    require(
        set(fresh) == set(CASES)
        and len(old) == 264
        and len(set(fresh.values())) == len(CASES)
        and old.isdisjoint(fresh.values()),
        "repeated founder",
    )
    return {"seed": SEED, "previous": earlier, "fresh": fresh}


def design(base, prior, install):
    # Limit E0 configuration changes to constructing this single manifest.
    with (
        patch.object(geo, "SEED", SEED),
        patch.object(geo.gen, "SEED", SEED),
        patch.dict(geo.ra.SIZES, held=len(CASES)),
    ):
        plan = geo.design(base, prior, install)
    require(len(plan["jobs"]) == BRANCHES and plan["seed"] == SEED, "slate mismatch")
    script = Path(__file__).resolve()
    plan["driver"] = plan["pins"][str(script)] = digest(script)
    return plan


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("archive", type=Path)
    parser.add_argument(
        "--prior",
        type=Path,
        nargs=3,
        required=True,
        metavar=("REALIZE", "SURVIVE", "GEO"),
    )
    parser.add_argument("--install", type=Path, required=True)
    parser.add_argument("--cpus", default=str(min(os.sched_getaffinity(0))))
    args = parser.parse_args()
    base = args.archive.resolve()
    prior = [p.resolve() for p in args.prior]
    cpus = geo.affinity(args.cpus)
    with patch.object(geo, "CASES", CASES), patch.object(geo, "make", make):
        geo.generate(base, len(cpus))
    folder = base / "actions/held"
    folder.mkdir(parents=True)
    write(folder / "founders.json", roster(base, prior))
    plan = design(base, prior, args.install.resolve())
    shutil.copyfile(Path(__file__), folder / "driver.py")
    write(folder / "PLAN.json", plan)
    print("plan", digest(folder / "PLAN.json"), flush=True)
    geo.ra.run(folder, plan, cpus)


if __name__ == "__main__":
    main()
