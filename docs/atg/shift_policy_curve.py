"""Exploratory one-job checkpoint and path pricing limits under immediate release."""

import argparse
import sys
from collections import Counter
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

from frontier_actions import digest, invoke, ledger, read, require, table
from geo_actions import affinity
from shift_policy_audit import inspect
from shift_policy_prefix import dispatch
from shift_policy_run import admit, installation, purchase

CAPS = {"single": 500000000, "one": 1000000, "five": 5000000, "ten": 10000000}


def single(q, row, root, cpu, check):
    """Reuse the checked paired invocation with just one job and one round."""
    args = purchase(q, row, "advance", cpu, True)[0]["argv"]
    binary = installation(q) / "bin/larch3"
    solve = args[args.index(str(binary)) :]
    solve[solve.index("--out") + 1] = root / "run"
    for flag in ("--slice-jobs", "--rounds"):
        solve[solve.index(flag) + 1] = "1"
    replay = [
        sys.executable,
        "-B",
        installation(q) / "share/larch3/larch3_joint_replay.py",
        root / "run",
        "--larch3",
        binary,
    ]
    if not check:
        root.mkdir(exist_ok=True, parents=True)
    calls = []
    for name, cmd, ok in (("solve", solve, (0, 3)), ("check", replay, (0,))):
        file = root / (name + ".json")
        if not check and not file.exists():
            invoke(root, cmd, cpu, name, ok)
        call = read(file)
        expected = list(map(str, cmd[1:] if name == "check" else cmd))
        require(
            call["returncode"] in ok and call["argv"][-len(expected) :] == expected,
            "wrong call",
        )
        calls.append(call)
    return calls


def measure(q, row, mode, cpu, check):
    root = q / "policy/curve" / row["case"] / mode
    cap = CAPS[mode]
    if mode == "single":
        calls = single(q, row, root, cpu, check)
    else:
        calls = dispatch(
            root,
            installation(q),
            row,
            cpu,
            check,
            ["--paths-after", "0", "--path-work", str(cap)],
            4,
        )
    receipt = inspect(root, row, "advance", calls)
    jobs = [
        j
        for p in sorted((root / "run").glob("search-*"))
        for j in ledger(p)
        if j["event"] == "enrichment-job" and j["kind"] == "paths"
    ]
    require(
        len(jobs) == receipt["paths"] and all(j["work"] <= cap for j in jobs),
        "path allowance",
    )
    return {
        **receipt,
        "method": mode,
        "cap": cap,
        "paths_verified": sum(j["verified"] for j in jobs),
        "stops": ",".join(j["stop"] for j in jobs),
    }


def execute(q, cpus, check):
    root = q / "policy/curve"
    tasks = [(r, m) for r in admit(q, True) for m in CAPS]

    def lane(i):
        rows = []
        for r, m in tasks[i :: len(cpus)]:
            rows.append(measure(q, r, m, cpus[i], check))
            if len(rows) % 16 == 0:
                print(i, len(rows), flush=True)
        return rows

    with ThreadPoolExecutor(max_workers=len(cpus)) as pool:
        out = [r for group in pool.map(lane, range(len(cpus))) for r in group]
    out.sort(key=lambda r: (r["case"], r["method"]))
    path = root / "history.tsv"
    table(path, out, check=check or path.exists())
    for mode in CAPS:
        print(
            mode,
            Counter(
                j for r in out if r["method"] == mode for j in r["stops"].split(",")
            ),
        )
    print(len(out), digest(path), flush=True)


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("archive", type=Path)
    cli.add_argument("--cpus", required=True)
    cli.add_argument("--check", action="store_true")
    args = cli.parse_args()
    execute(args.archive.resolve(), affinity(args.cpus), args.check)
