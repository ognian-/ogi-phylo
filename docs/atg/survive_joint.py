"""Submit the full, locked fresh donor menu to four native guided search jobs."""

import argparse
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

from directed_trials import digest, read, save, tools
from qualify_joint import require
from realize_joint import SETTINGS, execute
from realize_joint_grade import records


def design(q, install, legacy):
    source = q / "actions/held/PLAN.json"
    frozen = q / "predict/freeze.json"
    choices = q / "predict/choices.tsv"
    require(digest(choices) == read(frozen)["choices_sha256"], "changed ranking")
    choices_by_case = {}
    for row in records(choices):
        case = choices_by_case.setdefault(row["case"], {})
        require(row["model"] not in case, "duplicate choice")
        case[row["model"]] = row["candidate_id"]
    jobs = {}
    for key, job in read(source)["jobs"].items():
        case = job["case"]
        paths = [*job["prefix"], *job["actions"], job["next"]]
        require(key == case + "/" + job["candidate_id"] and len(paths) <= 7, key)
        jobs[key] = paths
    require(len(jobs) == 720 and len(choices_by_case) == 60, "partial study")
    for case, models in choices_by_case.items():
        require(len(models) == 43, case)
        for tag in models.values():
            require(case + "/" + tag in jobs, (case, tag))
    pins = {source, frozen, choices, Path(__file__).with_name("realize_joint.py")}
    pins.update(Path(path) for paths in jobs.values() for path in paths)
    return {
        "driver": digest(Path(__file__)),
        "install": tools(install),
        "legacy": tools(legacy),
        "settings": [*SETTINGS, "--proof-discover"],
        "jobs": jobs,
        "choices": choices_by_case,
        "pins": {str(p): digest(p) for p in sorted(pins)},
    }


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("archive", type=Path)
    parser.add_argument("out", type=Path)
    parser.add_argument("--install", type=Path, required=True)
    parser.add_argument("--legacy", type=Path, required=True)
    parser.add_argument("--workers", type=int, default=4)
    args = parser.parse_args()
    folder = args.out.resolve()
    folder.mkdir(exist_ok=True, parents=True)
    plan = design(args.archive.resolve(), args.install.resolve(), args.legacy.resolve())
    lock = folder / "PLAN.json"
    if not lock.exists():
        save(lock, plan)
    require(plan == read(lock), "changed plan")
    with ThreadPoolExecutor(args.workers) as pool:
        for i, k in enumerate(
            pool.map(lambda key: execute(folder, plan, key), sorted(plan["jobs"])), 1
        ):
            print(i, k, flush=True)


if __name__ == "__main__":
    main()
