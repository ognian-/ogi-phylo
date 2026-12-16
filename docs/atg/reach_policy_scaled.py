"""Exploratory fourfold DAG budgets on the three interrupted singleton regional jobs."""

import argparse
import sys
from concurrent.futures import ThreadPoolExecutor
from itertools import product
from pathlib import Path
from queue import Empty, Queue

from construct_panel_donors import call
from frontier_actions import digest, read, require, table, write
from geo_actions import affinity
from reach_policy_audit import inspect
from reach_policy_dag import dag_owners
from reach_policy_grade import paired, previous, totals
from reach_policy_plan import ARMS, PANELS
from reach_policy_run import command, location
from survive_predict import read_rows

BUDGET = 4 * PANELS["main"]["cap"]


def scaled(install, root, r, arm, panel, cpu, check):
    folder = location(root, r, arm, panel)
    require(
        digest(Path(r["source"])) == r["source_sha"]
        and digest(Path(r["owner"]) / "proof.txt") == r["proof_sha"],
        "unbound owner",
    )
    argv = command(install, folder, r, arm, panel)
    argv[argv.index("--online-work") + 1] = str(BUDGET)
    solve = call(folder, argv, cpu, "solve", (0, 2, 3, 124), check)
    replay = None
    if solve["returncode"] in (0, 3):
        argv = [
            sys.executable,
            "-B",
            install / "share/larch3/larch3_joint_replay.py",
            folder / "run",
            "--larch3",
            install / "bin/larch3",
        ]
        replay = call(folder, argv, cpu, "check", (0, 1, 2, 124), check)
    return solve, replay


def execute(archive, root, cpus, check):
    install, owners = dag_owners(archive, root, True)
    base = root / "main/jobs.tsv"
    selected = [
        r["case"]
        for r in read_rows(base)
        if r["arm"] == "release"
        and r["kind"] == "regional"
        and r["stop"] == "regional_resource_limit"
    ]
    require(selected == ["d1", "d3", "d4"], "changed selection")
    folder = root / "scaled"
    if not check:
        folder.mkdir(exist_ok=True)
    spec = {
        "cases": selected,
        "budget": BUDGET,
        "driver": digest(Path(__file__)),
        "prior_dag": digest(root / "dag/launch.json"),
        "selection": digest(base),
        "purpose": "Reprice each 512M singleton pre-selection exhaustion on the physical DAG at 2048M via all three matched arms.",
    }
    lock = folder / "launch.json"
    if not check and not lock.exists():
        write(lock, spec)
    require(read(lock) == spec, "changed scale protocol")
    print("sealed", digest(lock), flush=True)
    work = Queue()
    for c, arm in product(reversed(selected), ARMS):
        work.put((owners[c], arm))

    def lane(cpu):
        while True:
            try:
                row, arm = work.get_nowait()
            except Empty:
                return
            solve, replay = scaled(install, folder, row, arm, "main", cpu, check)
            print(
                cpu,
                row["case"],
                arm,
                solve["returncode"],
                replay["returncode"] if replay else None,
                round(solve["wall_ns"] / 1e9, 3),
                work.qsize(),
                flush=True,
            )

    with ThreadPoolExecutor(max_workers=len(cpus)) as pool:
        list(pool.map(lane, cpus))
    data = [
        inspect(
            install,
            folder,
            owners[c],
            arm,
            "main",
            cpus[0],
            budget=BUDGET,
            run_call=scaled,
        )
        for c, arm in product(selected, ARMS)
    ]
    rows = [d[0] for d in data]
    output = {"history": rows, "summary": totals(rows)}
    for index, name in enumerate(("checkpoints", "jobs", "offers", "transfers"), 1):
        output[name] = [e for result in data for e in result[index]]
    output["pairs"] = paired(rows, output["jobs"], previous(archive, "main"))
    for name, records in output.items():
        path = folder / "main" / (name + ".tsv")
        table(path, records, check=check or path.exists())
        print(name, len(records), digest(path), flush=True)


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("archive", type=Path)
    cli.add_argument("--root", type=Path)
    cli.add_argument("--cpus", required=True)
    cli.add_argument("--check", action="store_true")
    args = cli.parse_args()
    archive = args.archive.resolve()
    root = args.root.resolve() if args.root else archive / "policy"
    execute(archive, root, affinity(args.cpus), args.check)
