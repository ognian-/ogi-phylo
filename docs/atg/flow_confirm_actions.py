"""Generate the E4 replication menus, before the forecast and choice lock.

No native branch runs here. flow_confirm_actions_run.py reads the sealed
decisions and executes only the paired comparisons that require two branches.
"""

import argparse
import os
from pathlib import Path
from unittest.mock import patch

import geo_actions as geo
from frontier_actions import digest, require, write

SEED = 7719305
CASES = [f"test-{i:03d}" for i in range(600)]


def make(job):
    geo.gen.SEED = SEED
    return geo.gen.make(job)


def roster(base, prior):
    def manifest(root, n):
        files = sorted((root / "physical/inputs").glob("*/0.pb"))
        names = {p.parent.name: geo.observations(p) for p in files}
        require(len(names) == n, "incomplete roster")
        return names

    earlier = {
        str(p): manifest(p, n) for p, n in zip(prior, (144, 60, 60, 120), strict=True)
    }
    fresh = manifest(base, len(CASES))
    old = {x for items in earlier.values() for x in items.values()}
    require(
        set(fresh) == set(CASES)
        and len(old) == 384
        and len(set(fresh.values())) == len(CASES)
        and old.isdisjoint(fresh.values()),
        "repeated founder",
    )
    return {"seed": SEED, "previous": earlier, "fresh": fresh}


def prefix_plan(base, prior):
    files = [
        Path(__file__).resolve(),
        Path(geo.__file__),
        Path(geo.gen.__file__),
        Path(geo.gen.f.__file__),
        base / "physical/test.jsonl",
        base / "physical/test-next.jsonl",
        base / "actions/founders.json",
    ]
    pins = {str(p.resolve()): digest(p) for p in files}
    inputs = {
        str(p.relative_to(base)): digest(p)
        for p in sorted((base / "physical/inputs").glob("*/*.pb"))
    }
    return {
        "cases": CASES,
        "seed": SEED,
        "prior": list(map(str, prior)),
        "pins": pins,
        "inputs": inputs,
    }


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("archive", type=Path)
    parser.add_argument(
        "--prior",
        type=Path,
        nargs=4,
        required=True,
        metavar=("REALIZE", "SURVIVE", "GEO", "FLOW"),
    )
    parser.add_argument("--cpus", default=str(min(os.sched_getaffinity(0))))
    args = parser.parse_args()
    base = args.archive.resolve()
    prior = [p.resolve() for p in args.prior]
    cpus = geo.affinity(args.cpus)
    with patch.object(geo, "CASES", CASES), patch.object(geo, "make", make):
        geo.generate(base, len(cpus))
    folder = base / "actions"
    folder.mkdir()
    write(folder / "founders.json", roster(base, prior))
    write(folder / "PREFIX.json", prefix_plan(base, prior))
    print("prefix plan", digest(folder / "PREFIX.json"), flush=True)


if __name__ == "__main__":
    main()
