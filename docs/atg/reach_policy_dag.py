"""Secondary test on the full physical source DAG granting nonempty exchange inputs."""

import argparse
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path
from queue import Empty, Queue

from frontier_actions import digest, read, require, table, write
from geo_actions import affinity
from reach_policy_grade import grade_owners
from reach_policy_run import launch, purchase, tasks


def dag_owners(archive, root, check):
    """Use exactly the historical DAG and the same literal incumbent."""
    install = Path(read(root / "launch.json")["install"])
    records = launch(archive, root, install, True)
    owners = {}
    for name, r in records.items():
        witness = Path(r["tree"])
        path = witness.with_name("source.pb")
        prior = witness.parent.parent / "replay.json"
        replay = read(prior)
        state = replay["grammar"]
        require(
            replay["scope"] == "all_topologies"
            and state["nodes"] <= state["edges"]
            and replay["best_checked"]["file_sha256"]
            == r["literal"]
            == state["witness_sha256"]
            and state["source_sha256"] == digest(path)
            and state["total"] == int(r["arrival"])
            and replay["observations_sha256"] == r["alignment"]
            and replay["reference_sha256"] == r["reference"],
            "wrong DAG owner",
        )
        owners[name] = {
            **r,
            "source": str(path),
            "source_sha": state["source_sha256"],
            "nodes": state["nodes"],
            "edges": state["edges"],
            "grammar_replay": digest(prior),
        }

    folder = root / "dag"
    if not check:
        folder.mkdir(exist_ok=True)
    file = folder / "owners.tsv"
    table(file, list(owners.values()), check=check or file.exists())
    record = {
        "primary_launch": digest(root / "launch.json"),
        "driver": digest(Path(__file__)),
        "owners": digest(file),
        "selection": "All original 10 physical grammars under the exact main arm settings. Historical panel extension following empty donor slots on singleton starts.",
    }
    lock = folder / "launch.json"
    if not check and not lock.exists():
        write(lock, record)
    require(read(lock) == record, "changed DAG control")
    print("sealed", digest(lock), flush=True)
    return install, owners


def execute(archive, root, cpus, check, commission, grade):
    install, owners = dag_owners(archive, root, check or grade)
    if commission:
        return
    folder = root / "dag"
    if not grade:
        work = Queue()
        for task in tasks(owners, ["main"]):
            work.put(task)

        def lane(cpu):
            n = 0
            while True:
                try:
                    row, arm, panel = work.get_nowait()
                except Empty:
                    return n
                solve, replay = purchase(install, folder, row, arm, panel, cpu, check)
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
                n += 1

        with ThreadPoolExecutor(max_workers=len(cpus)) as pool:
            require(sum(pool.map(lane, cpus)) == 30, "unfinished DAG panel")
        print("completed", 30, flush=True)
    grade_owners(archive, folder, ["main"], cpus, check, install, owners)


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("archive", type=Path)
    cli.add_argument("--root", type=Path)
    cli.add_argument("--cpus", required=True)
    cli.add_argument("--check", action="store_true")
    cli.add_argument("--commission", action="store_true")
    cli.add_argument("--grade-only", action="store_true")
    args = cli.parse_args()
    archive = args.archive.resolve()
    root = args.root.resolve() if args.root else archive / "policy"
    execute(
        archive, root, affinity(args.cpus), args.check, args.commission, args.grade_only
    )
