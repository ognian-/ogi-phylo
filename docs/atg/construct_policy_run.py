"""Restart the same fourth-job snapshot with three constructive budgets."""

import argparse
import sys
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

from construct_policy_freeze import PLAN, freeze
from frontier_actions import digest, invoke, read, require, table, write
from geo_actions import affinity
from survive_predict import read_rows


def installation(q, seed):
    return q / ("final" if int(seed) == PLAN["held"] else "pre") / "install"


def commands(q, arm, r, method):
    install = installation(q, r["seed"])
    exe = install / "bin/larch3"
    replay = install / "share/larch3/larch3_joint_replay.py"
    run = arm / "run"
    return [
        (
            "solve",
            [
                exe,
                "joint",
                "--shared-grammar",
                "--source",
                r["source"],
                "--grammar-snapshot",
                r["snapshot"],
                "--out",
                run,
                "--construct",
                method,
                "--unguided",
                "--rounds",
                "4",
                "--slice-jobs",
                "2",
                "--seed",
                "788039",
                "--proof-candidates",
                "0",
                "--seconds",
                "120",
                "--search-seconds",
                "16",
                "--proof-work",
                "3000000",
                "--proof-total-work",
                "3000000",
                "--verify-work",
                "120000000",
                "--proof-preflight",
            ],
            (0, 3),
        ),
        ("check", [sys.executable, "-B", replay, run, "--larch3", exe], (0,)),
    ]


def files(q, row, method):
    return q / "policy" / row["seed"] / row["case"] / method


def perform(q, row, method, cpu, check):
    root = files(q, row, method)
    if not check:
        root.mkdir(exist_ok=True, parents=True)
    require(
        digest(Path(row["snapshot"]) / "COMMIT.txt") == row["commit"]
        and digest(Path(row["snapshot"]) / "witness.pb") == row["literal"]
        and digest(Path(row["source"])) == row["source_sha"],
        "unmatched original input",
    )
    calls = []
    for name, args, accepted in commands(q, root, row, method):
        file = root / (name + ".json")
        if not check and not file.exists():
            invoke(root, args, cpu, name, accepted)
        call = read(file)
        expected = list(map(str, args[1:] if name == "check" else args))
        require(
            call["returncode"] in accepted
            and call["argv"][-len(expected) :] == expected,
            "wrong call",
        )
        calls.append(call)
    return calls


def launch(q, seed, check):
    freeze(q)
    base = q / "policy" / str(seed)
    paths = [
        base / "roster.tsv",
        q / "policy/freeze.json",
        installation(q, seed) / "bin/larch3",
        installation(q, seed) / "share/larch3/larch3_joint_replay.py",
        Path(__file__).resolve(),
        Path(__file__).with_name("construct_policy_select.py").resolve(),
    ]
    if seed == PLAN["held"]:
        paths.extend([q / "spectral/freeze.json", q / "schedule/producer/start.json"])
    file = base / "launch.json"
    rec = {"files": {str(p): digest(p) for p in paths}}
    if not check and not file.exists():
        write(file, rec)
    require(read(file) == rec, "changed launch")
    return read_rows(base / "roster.tsv")


def execute(q, seed, cpus, check):
    from construct_policy_audit import audit

    roster = launch(q, seed, check)
    tasks = [
        (r, m)
        for r in sorted(roster, key=lambda row: -int(row["spread"]))
        for m in PLAN["arms"]
    ]

    def lane(i):
        rows = []
        for r, m in tasks[i :: len(cpus)]:
            calls = perform(q, r, m, cpus[i], check)
            rows.append(audit(q, r, m, calls))
            if len(rows) % 16 == 0:
                print(seed, i, len(rows), flush=True)
        return rows

    with ThreadPoolExecutor(max_workers=len(cpus)) as pool:
        outcomes = [r for rows in pool.map(lane, range(len(cpus))) for r in rows]
    outcomes.sort(key=lambda r: (r["case"], r["method"]))
    require(len(outcomes) == len(tasks), "incomplete slate")
    path = q / "policy" / str(seed) / "history.tsv"
    table(path, outcomes, check=check or path.exists())
    print(seed, len(outcomes), digest(path), flush=True)


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("archive", type=Path)
    cli.add_argument(
        "--seeds", type=int, nargs="+", default=[PLAN["held"], *PLAN["train"]]
    )
    cli.add_argument("--cpus", required=True)
    cli.add_argument("--check", action="store_true")
    args = cli.parse_args()
    for seed in args.seeds:
        execute(args.archive.resolve(), seed, affinity(args.cpus), args.check)
