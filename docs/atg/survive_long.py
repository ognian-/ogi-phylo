"""One 60M ordinary producer vs the split 20M natural discovery schedules."""

import argparse
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

import frontier_natural as base
import survive_natural as study

CASES = ("series/d4", "series/d1", "series/d7", "series/d3", "compact/d8", "series/d8")
CAP = 60_000_000


def plan(study_root, dest, cpus):
    parent = base.read(study_root / "PLAN.json")
    tasks = {}
    files = {study_root / "PLAN.json"}
    for i, key in enumerate(CASES):
        case = parent["tasks"][key + "/refresh"]
        command = list(case["solve"])
        files.update(map(Path, (command[0], command[command.index("--source") + 1])))
        base.require(command[command.index("--proof-work") + 1] == str(base.PROOF), key)
        command[command.index("--proof-work") + 1] = str(CAP)
        out = dest / "runs" / key / "run"
        command[command.index("--out") + 1] = str(out)
        tasks[key] = {"cpu": cpus[i % 2], "solve": command}
        for phase in ("replay", "legacy"):
            args = list(case[phase])
            files.update(map(Path, (args[2], args[5])))
            args[3] = str(out)
            tasks[key][phase] = args
    pins = {str(f): base.pin(f) for f in files}
    for path in files:
        if path != study_root / "PLAN.json":
            base.require(parent["pins"][str(path)] == pins[str(path)], str(path))
    return {"pins": pins, "tasks": tasks}


def capture(args):
    dest = args.dest.resolve()
    dest.mkdir(exist_ok=True, parents=True)
    spec = plan(args.study.resolve(), dest, args.cpus)
    base.store(dest / "PLAN.json", spec)

    def lane(cpu):
        for key in CASES:
            if spec["tasks"][key]["cpu"] == cpu:
                study.execute(dest, key, spec["tasks"][key])

    with ThreadPoolExecutor(max_workers=2) as pool:
        list(pool.map(lane, args.cpus))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("study", type=Path)
    parser.add_argument("dest", type=Path)
    parser.add_argument("--cpus", nargs=2, type=int, default=[13, 14])
    args = parser.parse_args()
    base.require(args.cpus[0] != args.cpus[1], "distinct CPU IDs")
    capture(args)


if __name__ == "__main__":
    main()
