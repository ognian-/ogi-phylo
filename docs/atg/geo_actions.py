"""Generate and run the blinded four-job action panel on 60 fresh founders.

This stage executes the complete slate, including the independent evidence
replayer. It does not read the replay outputs or any endpoints. Use
geo_actions_grade.py separately once predictions have been frozen.
"""

import argparse
import json
import os
import shutil
from concurrent.futures import ProcessPoolExecutor
from pathlib import Path

import realize_actions as ra
import realize_trials as gen
from frontier_actions import digest, require, write
from survive_actions import observations

SEED = 7719303
ROUNDS = 4
CASES = [f"test-{i:03d}" for i in range(60)]
SETTINGS = list(ra.SETTINGS)
SETTINGS[SETTINGS.index("--rounds") + 1] = str(ROUNDS)


def make(job):
    gen.SEED = SEED
    return gen.make(job)


def generate(base, workers):
    folder = base / "physical"
    folder.mkdir(parents=True)
    with ProcessPoolExecutor(max_workers=workers) as pool:
        rows = list(pool.map(make, [(folder, c) for c in CASES]))
    for i, filename in enumerate(("test.jsonl", "test-next.jsonl")):
        path = folder / filename
        with path.open("x") as f:
            for pair in rows:
                print(json.dumps(pair[i], separators=(",", ":")), file=f)
    print("prefix", digest(folder / "test.jsonl"), flush=True)


def roster(base, prior):
    def manifest(root, n):
        files = sorted((root / "physical/inputs").glob("*/0.pb"))
        names = {p.parent.name: observations(p) for p in files}
        require(len(names) == n, "incomplete roster")
        return names

    earlier = {str(p): manifest(p, n) for p, n in zip(prior, (144, 60), strict=True)}
    fresh = manifest(base, 60)
    old = {x for items in earlier.values() for x in items.values()}
    require(
        len(old) == 204
        and len(set(fresh.values())) == 60
        and old.isdisjoint(fresh.values()),
        "repeated founder",
    )
    return {"seed": SEED, "previous": earlier, "fresh": fresh}


def design(base, prior, install):
    gen.SEED = SEED
    plan = ra.assemble(base, "held", install)
    script = Path(__file__).resolve()
    for path in (
        script,
        Path(gen.__file__),
        Path(ra.__file__),
        script.with_name("frontier_actions.py"),
        script.with_name("frontier_trials.py"),
        script.with_name("survive_actions.py"),
        base / "actions/held/founders.json",
        base / "physical/test-next.jsonl",
    ):
        plan["pins"][str(path.resolve())] = digest(path)
    plan.update(
        seed=SEED,
        settings=SETTINGS,
        driver=digest(script),
        prior=list(map(str, prior)),
        install=str(install),
    )
    return plan


def affinity(ids):
    cpus = list(map(int, ids.split(",")))
    require(
        set(cpus) <= os.sched_getaffinity(0) and len(cpus) == len(set(cpus)),
        "invalid CPUs",
    )
    os.sched_setaffinity(0, cpus)
    return cpus


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("archive", type=Path)
    parser.add_argument(
        "--prior", type=Path, nargs=2, required=True, metavar=("REALIZE", "SURVIVE")
    )
    parser.add_argument("--install", type=Path, required=True)
    parser.add_argument("--cpus", default=str(min(os.sched_getaffinity(0))))
    args = parser.parse_args()
    base = args.archive.resolve()
    prior = [p.resolve() for p in args.prior]
    cpus = affinity(args.cpus)
    generate(base, len(cpus))
    folder = base / "actions/held"
    folder.mkdir(parents=True)
    write(folder / "founders.json", roster(base, prior))
    plan = design(base, prior, args.install.resolve())
    shutil.copyfile(Path(__file__), folder / "driver.py")
    write(folder / "PLAN.json", plan)
    print("plan", digest(folder / "PLAN.json"), flush=True)
    ra.run(folder, plan, cpus)


if __name__ == "__main__":
    main()
