"""Pay every registered policy and checkpoint size from an immutable input owner."""

import argparse
import sys
from concurrent.futures import ThreadPoolExecutor
from itertools import product
from pathlib import Path
from queue import Empty, Queue

from construct_panel_donors import call
from frontier_actions import digest, read, require, write
from geo_actions import affinity
from resume_policy_plan import PLAN
from resume_policy_roster import inputs

WORK = {"fresh": 64000000, "historical": 512000000}
PROOF = 3000000
VERIFY = 7000000
SCOPES = tuple(WORK)


def location(q, r, m, k):
    return q / "policy" / r["scope"] / "runs" / r["case"] / m / str(k)


def command(install, root, r, m, k):
    pos, cap, step = PLAN["schedules"][m]
    args = [
        install / "bin/larch3",
        "joint",
        "--source",
        r["source"],
        "--out",
        root / "run",
        "--shared-grammar",
        "--unguided",
        "--seed",
        PLAN["search_seed"],
        "--rounds",
        PLAN["jobs"] // k,
        "--slice-jobs",
        k,
        "--seconds",
        240,
        "--search-seconds",
        60,
        "--proof-candidates",
        0,
        "--proof-work",
        PROOF,
        "--proof-total-work",
        PROOF,
        "--verify-work",
        VERIFY,
        "--verify-total-work",
        VERIFY,
        "--proof-preflight",
        "--online-work",
        WORK[r["scope"]],
        "--paths-after",
        pos,
        "--path-work",
        cap,
    ]
    if step:
        args.extend(["--path-step", step])
    if r["snapshot"]:
        args.extend(["--grammar-snapshot", r["snapshot"]])
    return list(map(str, args))


def launch(q, install, scope, check):
    root = q / "policy" / scope
    rows = inputs(q, scope, True)
    paths = [
        root / "owners.tsv",
        q / "policy/plan.json",
        install / "bin/larch3",
        install / "share/larch3/larch3_joint_replay.py",
        Path(__file__).resolve(),
        Path(__file__).with_name("resume_policy_roster.py").resolve(),
    ]
    if scope == "fresh":
        paths.extend(
            [
                q / "panel/registration.json",
                q / "panel/start.json",
                q / "policy/prefix.json",
                q / "policy/roster.tsv",
            ]
        )
    record = {
        "install": str(install),
        "scope": scope,
        "work": WORK[scope],
        "proof": PROOF,
        "verify": VERIFY,
        "pins": {str(p): digest(p) for p in paths},
    }
    lock = root / "launch.json"
    if not check and not lock.exists():
        write(lock, record)
    require(read(lock) == record, "changed dispatch")
    return rows


def purchase(q, install, r, m, k, cpu, check):
    root = location(q, r, m, k)
    require(
        digest(Path(r["source"])) == r["source_sha"]
        and digest(Path(r["tree"])) == r["literal"],
        "input change",
    )
    if r["snapshot"]:
        require(
            digest(Path(r["snapshot"]) / "COMMIT.txt") == r["commit"], "snapshot change"
        )
    solve = call(
        root, command(install, root, r, m, k), cpu, "solve", (0, 3, 2, 124), check
    )
    if solve["returncode"] not in (0, 3):
        print("unresolved", r["case"], m, k, solve["returncode"], flush=True)
        return solve, None
    replay = [
        sys.executable,
        "-B",
        install / "share/larch3/larch3_joint_replay.py",
        root / "run",
        "--larch3",
        install / "bin/larch3",
    ]
    receipt = call(root, replay, cpu, "check", (0,), check)
    return solve, receipt


def purchases(rows):
    # Interleave panels. Start the more expensive historical owners early.
    fresh = list(product(rows.get("fresh", []), PLAN["schedules"], PLAN["slices"]))
    ranks = ["d4", "d1", "d3", "d7", "d8", "d9", "d10", "d6", "d5", "d2"]
    records = sorted(rows.get("historical", []), key=lambda r: ranks.index(r["case"]))
    historical = [
        (r, m, k) for k in PLAN["slices"] for m in PLAN["schedules"] for r in records
    ]
    while fresh or historical:
        if historical:
            yield historical.pop(0)
        yield from fresh[:6]
        del fresh[:6]


def execute(q, install, scopes, cpus, check):
    rows = {s: launch(q, install, s, check) for s in scopes}
    jobs = Queue()
    for task in purchases(rows):
        jobs.put(task)
    n = jobs.qsize()

    def lane(i):
        done = 0
        while True:
            try:
                r, m, k = jobs.get_nowait()
            except Empty:
                return done
            purchase(q, install, r, m, k, cpus[i], check)
            done += 1
            if done % 12 == 0:
                print(i, done, jobs.qsize(), flush=True)

    with ThreadPoolExecutor(max_workers=len(cpus)) as pool:
        require(sum(pool.map(lane, range(len(cpus)))) == n, "incomplete dispatch")
    print("completed", n, flush=True)


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("archive", type=Path)
    cli.add_argument("install", type=Path)
    cli.add_argument("--scopes", nargs="+", choices=SCOPES, default=SCOPES)
    cli.add_argument("--cpus", required=True)
    cli.add_argument("--check", action="store_true")
    args = cli.parse_args()
    execute(
        args.archive.resolve(),
        args.install.resolve(),
        args.scopes,
        affinity(args.cpus),
        args.check,
    )
