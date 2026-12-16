"""Pay the registered online policies and independently replay every finished run."""

import argparse
import sys
from concurrent.futures import ThreadPoolExecutor
from itertools import product
from pathlib import Path
from queue import Empty, Queue

from construct_panel_donors import call
from frontier_actions import digest, read, require, write
from geo_actions import affinity
from reach_policy_plan import ARMS, HERE, PANELS, PLAN, seal
from resume_policy_run import command as previous_command


def command(install, root, row, arm, panel):
    spec = PANELS[panel]
    argv = previous_command(install, root, row, "resume", spec["slice"])
    for name, value in (("--rounds", spec["rounds"]), ("--online-work", spec["cap"])):
        argv[argv.index(name) + 1] = str(value)
    require(
        all(
            int(argv[argv.index("--" + k.replace("_", "-")) + 1]) == PLAN[k]
            for k in ("seed", "seconds", "search_seconds", "proof_work", "verify_work")
        ),
        "changed settings",
    )
    return [*argv, *ARMS[arm]]


def launch(archive, root, install, check):
    rows = seal(archive, True)
    paths = [
        archive / "policy/plan.json",
        archive / "policy/owners.tsv",
        install / "bin/larch3",
        install / "share/larch3/larch3_joint_replay.py",
        *(
            HERE / (name + ".py")
            for name in (
                "reach_policy_plan",
                "reach_policy_run",
                "resume_policy_run",
                "resume_policy_plan",
                "construct_panel_donors",
                "temporal_frozen",
            )
        ),
    ]
    record = {"install": str(install), "pins": {str(p): digest(p) for p in paths}}
    path = root / "launch.json"
    if not check and not path.exists():
        root.mkdir(exist_ok=True, parents=True)
        write(path, record)
    require(read(path) == record, "changed dispatch")
    return rows


def location(root, row, arm, panel):
    return root / panel / "runs" / row["case"] / arm


def purchase(install, root, row, arm, panel, cpu, check):
    folder = location(root, row, arm, panel)
    require(
        digest(Path(row["source"])) == row["source_sha"]
        and digest(Path(row["owner"]) / "proof.txt") == row["proof_sha"],
        "unbound owner",
    )
    result = call(
        folder,
        command(install, folder, row, arm, panel),
        cpu,
        "solve",
        (0, 2, 3, 124),
        check,
    )
    replay = None
    if result["returncode"] in (0, 3):
        argv = [
            sys.executable,
            "-B",
            install / "share/larch3/larch3_joint_replay.py",
            folder / "run",
            "--larch3",
            install / "bin/larch3",
        ]
        replay = call(folder, argv, cpu, "check", (0, 1, 2, 124), check)
    return result, replay


def tasks(rows, panels):
    priority = ["d2", "d4", "d1", "d3", "d7", "d8", "d9", "d10", "d6", "d5"]
    for panel in panels:
        for case, arm in product(priority, ARMS):
            if case in PANELS[panel]["cases"]:
                yield rows[case], arm, panel


def execute(archive, root, install, panels, cpus, check):
    rows = launch(archive, root, install, check)
    queue = Queue()
    for task in tasks(rows, panels):
        queue.put(task)
    count = queue.qsize()

    def lane(cpu):
        completed = 0
        while True:
            try:
                row, arm, panel = queue.get_nowait()
            except Empty:
                return completed
            solve, replay = purchase(install, root, row, arm, panel, cpu, check)
            code = replay["returncode"] if replay else None
            completed += 1
            if not check or code != 0:
                print(
                    cpu,
                    panel,
                    row["case"],
                    arm,
                    solve["returncode"],
                    code,
                    round(solve["wall_ns"] / 1e9, 3),
                    queue.qsize(),
                    flush=True,
                )

    with ThreadPoolExecutor(max_workers=len(cpus)) as pool:
        require(sum(pool.map(lane, cpus)) == count, "lost dispatch")
    print("completed", count, flush=True)


def options(cli, *, install=False):
    cli.add_argument("archive", type=Path)
    if install:
        cli.add_argument("install", type=Path)
    cli.add_argument("--root", type=Path)
    cli.add_argument("--panels", nargs="+", choices=PANELS, default=list(PANELS))
    cli.add_argument("--cpus", required=True)
    cli.add_argument("--check", action="store_true")
    args = cli.parse_args()
    args.archive = args.archive.resolve()
    args.root = args.root.resolve() if args.root else args.archive / "policy"
    require(len(set(args.panels)) == len(args.panels), "duplicate panel")
    args.cpus = affinity(args.cpus)
    return args


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    args = options(cli, install=True)
    execute(
        args.archive,
        args.root,
        args.install.resolve(),
        args.panels,
        args.cpus,
        args.check,
    )
