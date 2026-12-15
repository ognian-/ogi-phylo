"""Run frozen physical nominations with the new joint controller and old replayer.

Pass the experiment archive root, a fresh output directory and two install
prefixes. Jobs are identified by founder and exact submission. Identical
nominations share a job. No observed outcome influences the menu.
"""

import argparse
import csv
import json
import sys
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

from directed_trials import digest, invoke, read, save, tools

SETTINGS = [
    "--rounds",
    "4",
    "--slice-jobs",
    "1",
    "--search-seconds",
    "16",
    "--seconds",
    "180",
    "--seed",
    "788039",
    "--proof-candidates",
    "0",
    "--proof-work",
    "5000000",
    "--proof-total-work",
    "30000000",
    "--verify-total-work",
    "120000000",
    "--proof-reserve",
    "--proof-refresh",
    "--proof-refresh-guide",
    "--proof-compact",
    "--proof-keep-guide",
    "--route",
    "exchange",
    "--route-work",
    "300000000",
    "--access-work",
    "30000000",
    "--access-panel",
    "40",
    "--access-screen",
    "--access-request-only",
    "--post-request",
    "single",
    "--access-incremental",
]


def design(q, install, legacy):
    sources = [
        q / "actions/held/PLAN.json",
        q / "phase/search/PLAN.json",
        q / "geometry/choices.tsv",
    ]
    original, extra = map(read, sources[:2])
    jobs = {**original["jobs"], **extra["jobs"]}
    assignments = {}
    with sources[2].open() as stream:
        for r in csv.DictReader(stream, delimiter="\t"):
            if r["model"] in (
                "hold",
                "carry",
                "first",
                "spectral",
                "greedy",
                "history",
            ):
                assignments.setdefault(r["case"], {})[r["model"]] = r["candidate_id"]
    chosen = {}
    for case, models in assignments.items():
        models.update(packed="0-packed", graft="0-graft", phase="0-phase")
        if len(models) != 9:
            raise ValueError(case)
        for tag in models.values():
            k = case + "/" + tag
            j = jobs[k]
            paths = [*j["prefix"], *j["actions"], j["next"]]
            if j["case"] != case or len(paths) > 7:
                raise ValueError(k)
            chosen[k] = paths
    if len(assignments) != 60:
        raise ValueError("partial held set")
    return {
        "driver": digest(Path(__file__)),
        "install": tools(install),
        "legacy": tools(legacy),
        "settings": SETTINGS,
        "choices": assignments,
        "jobs": chosen,
        "pins": {
            str(p): digest(Path(p))
            for p in [*sources, *(p for v in chosen.values() for p in v)]
        },
    }


def command(folder, plan, key):
    paths = plan["jobs"][key]
    path = folder / "runs" / key
    argv = [
        plan["install"]["exe"],
        "joint",
        "--shared-grammar",
        "--source",
        paths[0],
        "--out",
        str(path),
        *plan["settings"],
    ]
    for f in paths[1:]:
        argv.extend(["--donor", f])
    legacy = plan["legacy"]
    return (
        path,
        argv,
        [sys.executable, "-B", legacy["helper"], str(path), "--larch3", legacy["exe"]],
    )


def execute(folder, plan, key):
    path, argv, check = command(folder, plan, key)
    path.parent.mkdir(parents=True, exist_ok=True)
    if not path.exists():
        _, stats = invoke(argv, (0, 3))
        save(path / "solve.json", stats)
    if not (path / "replay.json").exists():
        data, stats = invoke(check, (0,))
        save(path / "check.json", stats)
        save(path / "replay.json", json.loads(data))
    return key


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("archive", type=Path)
    parser.add_argument("out", type=Path)
    parser.add_argument("--install", required=True, type=Path)
    parser.add_argument("--legacy", required=True, type=Path)
    parser.add_argument("--workers", type=int, default=6)
    args = parser.parse_args()
    output = args.out.resolve()
    output.mkdir(exist_ok=True, parents=True)
    plan = design(args.archive.resolve(), args.install.resolve(), args.legacy.resolve())
    lock = output / "PLAN.json"
    if not lock.exists():
        save(lock, plan)
    if read(lock) != plan:
        raise ValueError("experiment changed")
    with ThreadPoolExecutor(args.workers) as pool:
        for i, k in enumerate(
            pool.map(lambda key: execute(output, plan, key), sorted(plan["jobs"])), 1
        ):
            print(i, k, flush=True)


if __name__ == "__main__":
    main()
