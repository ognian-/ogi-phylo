"""Capture matched refresh-guide interventions on historical cold starts."""

import argparse
import concurrent.futures
import os
import sys
from pathlib import Path

import frontier_natural as base

# Keep each pair on one CPU. The first nine pairs use the archived seed.
# d10 is a targeted sensitivity check, not eight additional founders.
LANES = (
    (
        "main/d8/keep-refresh",
        "main/d6/refresh",
        "main/d7/refresh",
        "main/d9/refresh",
        "main/d5/refresh",
    ),
    (
        "main/d10/refresh",
        "main/d2/refresh",
        "wide/d7/keep-refresh",
        "main/d8/compact-refresh",
    ),
)
ARMS = ("refresh", "reguide")


def pairs():
    for lane, catalog in enumerate(LANES):
        for key in catalog:
            group, case, mode = key.split("/")
            tag = case + ("-pairs" if mode == "compact-refresh" else "")
            yield f"{group}/{tag}", key, lane, base.SEED
    for i in range(1, 9):
        yield f"seeds/d10-{i}", "main/d10/refresh", i % 2, base.SEED + 1009 * i


def plan(folder, install, prior, cpus):
    base.require(len(set(cpus)) == len(cpus) and cpus, "different CPUs required")
    old = base.read(prior / "PLAN.json")
    exe = install / "bin/larch3"
    replay = install / "share/larch3/larch3_joint_replay.py"
    files = [exe, replay, prior / "PLAN.json", Path(base.__file__)]
    tasks = {}
    for pair, key, lane, seed in pairs():
        if len(cpus) == 5:
            # Keep each of the two expensive d7 pairs on a dedicated lane.
            placement = {
                "main/d7": 0,
                "wide/d7": 1,
                "main/d10": 2,
                "main/d8": 3,
                "main/d8-pairs": 4,
                "main/d6": 2,
                "main/d9": 2,
                "main/d2": 3,
                "main/d5": 4,
            }
            lane = placement.get(pair, 2 + ((seed - base.SEED) // 1009) % 3)
        lane %= len(cpus)
        original = old["tasks"][key]
        for arm in ARMS:
            name = pair + "/" + arm
            out = str(folder / "runs" / name / "run")
            solve = original["solve"][:]
            solve[0] = str(exe)
            solve[solve.index("--out") + 1] = out
            solve[solve.index("--seed") + 1] = str(seed)
            if arm == "reguide":
                solve.append("--proof-refresh-guide")
            task = {"cpu": cpus[lane], "solve": solve, "original": key, "seed": seed}
            for phase in ("replay", "legacy"):
                command = original[phase][:]
                command[0], command[3] = sys.executable, out
                if phase == "replay":
                    command[2], command[5] = str(replay), str(exe)
                task[phase] = command
            tasks[name] = task
    pins = {str(f): base.pin(f) for f in files}
    for path, digest in old["pins"].items():
        base.require(base.pin(Path(path)) == digest, path)
        pins[path] = digest
    return {
        "install": str(install),
        "prior": str(prior),
        "tasks": tasks,
        "pins": pins,
        "cpus": cpus,
    }


def capture(folder, install, prior, cpus, lanes):
    base.require(set(lanes) <= set(cpus) <= os.sched_getaffinity(0), "unavailable lane")
    folder.mkdir(exist_ok=True, parents=True)
    spec = plan(folder, install, prior, cpus)
    base.store(folder / "PLAN.json", spec)

    def lane(cpu):
        for name, task in spec["tasks"].items():
            if task["cpu"] != cpu:
                continue
            d = folder / "runs" / name
            d.mkdir(exist_ok=True, parents=True)
            for phase in ("solve", "replay", "legacy"):
                f = d / (phase + ".json")
                if not f.exists():
                    base.store(f, base.invoke(d, phase, task))
                status = base.read(f)["returncode"]
                base.require(
                    status in ((0, 3) if phase == "solve" else (0,)),
                    (name, phase, status),
                )
            r = base.read(d / "run/RESULT.json")
            print(
                name,
                r["best_checked"]["TOTAL"],
                r["lower_bound"],
                r["upper_bound"],
                r.get("refreshed_guides", 0),
                r["fresh_proof_work"],
                r["fresh_verify_work"],
                flush=True,
            )

    with concurrent.futures.ThreadPoolExecutor(len(cpus)) as pool:
        list(pool.map(lane, lanes))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("command", choices=("run", "grade"))
    parser.add_argument("out", type=Path)
    parser.add_argument("--prior", type=Path)
    parser.add_argument("--install", type=Path)
    parser.add_argument("--cpus", default="0,1")
    parser.add_argument("--lanes", help="Subset of CPUs for staged capture")
    args = parser.parse_args()
    folder = args.out.resolve()
    if args.command == "run":
        base.require(args.install and args.prior, "specify --prior and --install")
        cpus = list(map(int, args.cpus.split(",")))
        lanes = list(map(int, args.lanes.split(","))) if args.lanes else cpus
        capture(folder, args.install.resolve(), args.prior.resolve(), cpus, lanes)
    else:
        import realize_reguide_grade

        config = base.read(folder / "PLAN.json")
        expected = plan(
            folder, Path(config["install"]), Path(config["prior"]), config["cpus"]
        )
        for k, t in expected["tasks"].items():
            for phase in ("replay", "legacy"):
                t[phase][0] = config["tasks"][k][phase][0]
        base.require(
            expected == config, "capture plan, commands or input hashes changed"
        )
        realize_reguide_grade.grade(folder, config, list(pairs()))


if __name__ == "__main__":
    main()
