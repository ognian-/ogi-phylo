"""Exploratory eight-job extension of the historical four-job comparison."""

import argparse
from pathlib import Path

from construct_panel_donors import lanes, seal
from construct_records import tab
from foundry_schedule import request
from frontier_actions import ledger, read, require, table
from preserve_rights_open import invoke
from repairs_continuation import ARMS
from turns_signal_paid import paths


def run(study, cpus, check):
    pre = study / "release/install"
    exe = pre / "bin/larch3"
    base = study / "horizon"
    base.mkdir(exist_ok=True)
    old = study / "continuation"
    pins = old / "inputs.json"
    seal(pins, [Path(p) for p in read(pins)], True)
    source = old / "outcomes.tsv"
    files = [
        Path(__file__),
        exe,
        pre / "share/larch3/larch3_joint_replay.py",
        pins,
        source,
    ]
    seal(base / "inputs.json", files, check or (base / "inputs.json").exists())
    menu = [r for r in tab(source.read_bytes()) if r["arm"] != "full"]

    def buy(r, cpu):
        c, arm = r["case"], r["arm"]
        archive, src = paths(study, c)
        owner = read(archive / "RESULT.json")
        folder = base / c / arm
        cmd = request(exe, src, folder, "early5", archive / "grammar-000002")
        cmd[cmd.index("--seed") + 1] = 788039
        cmd[cmd.index("--rounds") + 1] = 4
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
        scores = {s["jobs"]: s["total"] for s in steps}
        require(scores.keys() == {0, 2, 4, 6, 8}, "partial horizon")
        require(
            [scores[j] for j in (0, 2, 4)]
            == [int(r[k]) for k in ("admitted", "job2", "job4")],
            "prefix mismatch",
        )
        scan = sum(
            e["work"] for e in ledger(folder / "run") if e["event"] == "construct"
        )
        require(scan == int(r["scan"]), "scan changed")
        result["work"] += scan
        print(c, arm, scores, result["work"], flush=True)
        return {
            "case": c,
            "arm": arm,
            "job4": scores[4],
            "job6": scores[6],
            "job8": scores[8],
            "work4": int(r["work"]),
            **result,
        }

    rows = lanes(menu, cpus, buy)
    table(base / "outcomes.tsv", rows, check=check or (base / "outcomes.tsv").exists())
    for arm in ("plain", "nni", "short"):
        print(
            arm,
            {
                k: sum(r[k] for r in rows if r["arm"] == arm)
                for k in ("job4", "job6", "job8", "work4", "work")
            },
        )


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("study", type=Path)
    cli.add_argument("--cpus", default="4,6,8,10")
    cli.add_argument("--check", action="store_true")
    args = cli.parse_args()
    run(args.study.resolve(), [int(cpu) for cpu in args.cpus.split(",")], args.check)
