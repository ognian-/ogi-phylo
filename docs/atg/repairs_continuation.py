"""Recheck both d4 moves and pay matched four-job continuations from historical grammars."""

import argparse
from pathlib import Path

from construct_panel_donors import lanes, seal
from foundry_schedule import request
from frontier_actions import ledger, read, require, table
from preserve_rights_open import invoke
from turns_signal_paid import paths

ARMS = {
    "plain": [],
    "nni": ["--construct", "alternatives", "--nni-mode", "refine-incumbent"],
    "short": ["--construct", "tbr", "--tbr-positions", "32"],
    "full": ["--construct", "tbr", "--tbr-positions", "0"],
}


def run(study, cpus, check):
    pre = study / "release/fan"
    exe = pre / "bin/larch3"
    base = study / "continuation"
    base.mkdir(exist_ok=True)
    cases = [f"d{i}" for i in [10, 4, 3, 1, 7, 8, 2, 5, 6, 9]]
    files = [Path(__file__), exe, pre / "share/larch3/larch3_joint_replay.py"]
    for c in cases:
        archive, src = paths(study, c)
        files.extend([src, archive / "grammar-000002/COMMIT.txt"])
    seal(base / "inputs.json", files, check or (base / "inputs.json").exists())

    def buy(pair, cpu):
        c, arm = pair
        archive, src = paths(study, c)
        prior = archive / "grammar-000002"
        owner = read(archive / "RESULT.json")
        folder = base / c / arm
        cmd = request(exe, src, folder, "early5", prior)
        cmd[cmd.index("--seed") + 1] = 788039
        if arm != "plain":
            cmd.extend([*ARMS[arm], "--construct-work", 500000000])
        result, steps = invoke(
            pre,
            folder,
            cmd,
            {
                "reference": owner["reference_sha256"],
                "alignment": owner["observations_sha256"],
            },
            cpu,
            check,
        )
        offers = [r for r in ledger(folder / "run") if r["event"] == "construct"]
        require(len(offers) == int(arm != "plain"), "missing scan")
        positions = {s["jobs"]: s["total"] for s in steps}
        require(positions.keys() == {0, 2, 4}, "incomplete tail")
        scan = sum(r["work"] for r in offers)
        result["work"] += scan
        row = dict(
            case=c,
            arm=arm,
            start=steps[0]["total"],
            admitted=positions[0],
            job2=positions[2],
            job4=positions[4],
            scan=scan,
            status=offers[0]["status"] if offers else "none",
            **result,
        )
        print(c, arm, row["start"], positions, row["status"], row["work"], flush=True)
        return row

    rows = lanes([(c, a) for c in cases for a in ARMS], cpus, buy)
    for c in cases:
        require(len({r["start"] for r in rows if r["case"] == c}) == 1, "basis")
    table(base / "outcomes.tsv", rows, check=check or (base / "outcomes.tsv").exists())
    for arm in ARMS:
        print(
            arm,
            {
                k: sum(r[k] for r in rows if r["arm"] == arm)
                for k in ("start", "admitted", "job2", "job4", "scan", "work")
            },
        )


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("study", type=Path)
    cli.add_argument("--cpus", default="4,6")
    cli.add_argument("--check", action="store_true")
    args = cli.parse_args()
    run(args.study.resolve(), [int(cpu) for cpu in args.cpus.split(",")], args.check)
