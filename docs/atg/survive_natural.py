"""Capture matched ordinary, refresh, repeated and adaptive lower-proof schedules.

Use run DEST --install PREFIX --legacy PREFIX. A second script,
survive_natural_grade.py DEST, validates saved outputs and produces the tables.
Timing is observational. The comparison fixes native meter limits and seeds.
"""

import argparse
import concurrent.futures
import csv
import os
import sys
from pathlib import Path

import frontier_natural as base

ARMS = ("ordinary", "refresh", "repeat", "discover")
FLAGS = {
    "ordinary": (),
    "repeat": (
        "--proof-reserve",
        "--proof-refresh",
        "--proof-discover",
        "--proof-discover-ordinary",
    ),
    "refresh": ("--proof-reserve", "--proof-refresh"),
    "discover": ("--proof-reserve", "--proof-refresh", "--proof-discover"),
}
CASES = ("d10", "d4", "d1", "d3", "d2", "d5", "d6", "d7", "d8", "d9")
SELECTED = (
    "test-001",
    "test-003",
    "test-009",
    "test-013",
    "test-022",
    "test-028",
    "test-032",
    "test-035",
    "test-039",
    "test-040",
    "test-044",
    "test-047",
    "test-049",
    "test-053",
    "test-055",
    "test-056",
    "test-057",
    "test-059",
)
GENERATED = ("hold", "graft")
LEGACY_FLAGS = ("--proof-refresh", "--proof-reserve", "--proof-refresh-guide")


def scenarios():
    # A small founder from each family first, before the expensive d-series.
    yield "series", "d10"
    for family in GENERATED:
        yield family, "test-049"
        yield family, "test-055"
    yield "compact", "d8"
    for case in CASES[1:]:
        yield "series", case
    yield "high", "d8"
    for case in SELECTED:
        if case in ("test-049", "test-055"):
            continue
        for family in GENERATED:
            yield family, case


def inputs(legacy):
    prior = legacy.parents[1] / "integrated"
    old = base.read(prior / "PLAN.json")
    with (prior / "portfolio.tsv").open() as f:
        selected = tuple(
            r["case"]
            for r in csv.DictReader(f, delimiter="\t")
            if int(r["lower_range"]) > 0
        )
    base.require(selected == SELECTED, "different historic cohort")
    files = [prior / "PLAN.json", prior / "portfolio.tsv", Path(base.__file__)]
    cases = {}
    for family, case in scenarios():
        if family in GENERATED:
            key = case + ("/hold" if family == "hold" else "/0-graft")
            paths = list(map(Path, old["jobs"][key]))
            base.require(all(base.pin(p) == old["pins"][str(p)] for p in paths), key)
            settings = [arg for arg in old["settings"] if arg not in LEGACY_FLAGS]
        else:
            paths = [base.source(case)]
            settings = [
                "--rounds",
                16,
                "--slice-jobs",
                1,
                "--search-seconds",
                16,
                "--seconds",
                420,
                "--seed",
                base.SEED,
                "--proof-candidates",
                0,
                "--proof-work",
                base.PROOF,
                "--proof-total-work",
                base.TOTAL,
                "--verify-work",
                base.VERIFY_HI,
                "--verify-total-work",
                base.VERIFY_HI if family == "high" else base.VERIFY,
            ]
            if family == "compact":
                settings.append("--proof-compact")
        files.extend(paths)
        cases[family, case] = (paths, settings)
    return cases, files


def replay(install, dest):
    return [
        sys.executable,
        "-B",
        str(install / "share/larch3/larch3_joint_replay.py"),
        str(dest),
        "--larch3",
        str(install / "bin/larch3"),
        "--millis",
        "180000",
        "--work",
        "8000000000",
    ]


def plan(folder, install, legacy, cpus):
    base.require(len(set(cpus)) == len(cpus) > 0, "distinct cores")
    cases, files = inputs(legacy)
    for prefix in (install, legacy):
        files.extend(
            (prefix / "bin/larch3", prefix / "share/larch3/larch3_joint_replay.py")
        )
    tasks = {}
    for i, ((family, case), (paths, settings)) in enumerate(cases.items()):
        for j, arm in enumerate(ARMS):
            key = f"{family}/{case}/{arm}"
            dest = folder / "runs" / key / "run"
            command = [
                install / "bin/larch3",
                "joint",
                "--shared-grammar",
                "--source",
                paths[0],
                "--out",
                dest,
                *settings,
                *FLAGS[arm],
            ]
            for file in paths[1:]:
                command.extend(["--donor", file])
            tasks[key] = {
                "cpu": cpus[(len(ARMS) * i + j) % len(cpus)],
                "solve": list(map(str, command)),
                "replay": replay(install, dest),
                "legacy": replay(legacy, dest),
            }
    return {
        "install": str(install),
        "legacy": str(legacy),
        "cpus": cpus,
        "pins": {str(f): base.pin(f) for f in set(files)},
        "tasks": tasks,
    }


def execute(folder, key, task):
    dest = folder / "runs" / key
    dest.mkdir(exist_ok=True, parents=True)
    for phase in ("solve", "replay", "legacy"):
        meta = dest / (phase + ".json")
        if not meta.exists():
            base.store(meta, base.invoke(dest, phase, task))
        status = base.read(meta)["returncode"]
        if status not in ((0, 3) if phase == "solve" else (0,)):
            print(key, phase, "failed", status, flush=True)
            if phase == "solve":
                return
    r = base.read(dest / "run/RESULT.json")
    print(
        key,
        r["status"],
        r["stop"],
        r["searches"],
        r["lower_bound"],
        r["upper_bound"],
        r["best_checked"]["TOTAL"],
        r["attempts"],
        r.get("proof_discoveries", 0),
        r.get("verified_discoveries", 0),
        r.get("discovery_gain", 0),
        r["fresh_proof_work"],
        r["fresh_verify_work"],
        flush=True,
    )


def run(folder, install, legacy, cpus):
    base.require(set(cpus) <= os.sched_getaffinity(0), "unavailable lane")
    folder.mkdir(exist_ok=True, parents=True)
    config = plan(folder, install, legacy, cpus)
    base.store(folder / "PLAN.json", config)

    def worker(cpu):
        for key, task in config["tasks"].items():
            if task["cpu"] == cpu:
                execute(folder, key, task)

    with concurrent.futures.ThreadPoolExecutor(len(cpus)) as pool:
        list(pool.map(worker, cpus))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("command", choices=("run", "plan"))
    parser.add_argument("out", type=Path)
    parser.add_argument("--install", type=Path, required=True)
    parser.add_argument("--legacy", type=Path, required=True)
    parser.add_argument("--cpus", default="0,1,2,3")
    args = parser.parse_args()
    cpus = list(map(int, args.cpus.split(",")))
    folder = args.out.resolve()
    if args.command == "run":
        run(folder, args.install.resolve(), args.legacy.resolve(), cpus)
    else:
        config = plan(folder, args.install.resolve(), args.legacy.resolve(), cpus)
        print(
            len(config["tasks"]),
            "trajectories and",
            len(config["pins"]),
            "distinct pins",
        )


if __name__ == "__main__":
    main()
