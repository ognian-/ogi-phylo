"""Meter shared tree reconnections and later search in the same 256M allowance."""

import argparse
import sys
from pathlib import Path

from construct_panel_donors import call, lanes, seal
from foundry_schedule import request
from frontier_actions import ledger, read, require, table
from turns_signal_paid import paths

LIMIT = 256_000_000
MENU = {
    "ordinary": (),
    "k32": ("32",),
    "small": ("2", "--tbr-smaller"),
    "cold": ("32", "--construct-passes", "3"),
    "reuse": ("32", "--construct-passes", "3", "--tbr-reuse"),
}


def run(study, cpus, check):
    pre = study / "release/rules"
    exe = pre / "bin/larch3"
    base = study / "history"
    base.mkdir(exist_ok=True)
    cases = [f"d{i}" for i in [4, 1, 3, 10, 7, 8, 2, 6, 9, 5]]
    files = [Path(__file__), exe, pre / "share/larch3/larch3_joint_replay.py"]
    for case in cases:
        archive, src = paths(study, case)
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
        cmd[cmd.index("--rounds") + 1] = 4
        cmd[cmd.index("--proof-candidates") : cmd.index("--seconds")] = [
            "--online-work",
            LIMIT,
            "--online-release",
            "--final-proofs",
            "3000000/12000000",
        ]
        if MENU[arm]:
            cmd.extend(
                [
                    "--construct",
                    "tbr",
                    "--tbr-positions",
                    *MENU[arm],
                    "--construct-work",
                    80000000,
                ]
            )
        paid = call(folder, cmd, cpu, "solve", (0, 3), check)
        validation = call(
            folder,
            [
                sys.executable,
                "-B",
                pre / "share/larch3/larch3_joint_replay.py",
                folder / "run",
                "--larch3",
                exe,
            ],
            cpu,
            "check",
            (0,),
            check,
        )
        audit = read(folder / "check.stdout")
        steps = [
            e for e in ledger(folder / "run") if e["event"] in ("commit", "pending")
        ]
        scans = [r for r in ledger(folder / "run") if r["event"] == "construct"]
        result = read(folder / "run/RESULT.json")
        charge = sum(r["work"] for r in scans)
        require(
            charge == result.get("construction_paid", 0)
            and result["online_used"] <= LIMIT,
            "charge",
        )
        require(
            all(
                result[field] == owner[field]
                for field in ("observations_sha256", "reference_sha256")
            ),
            "wrong source",
        )
        require(
            result["best_checked"]["TOTAL"] == audit["best_checked"]["TOTAL"]
            and max((int(e["lower_bound"]) for e in audit["evidence"]), default=None)
            == result["lower_bound"],
            "endpoint",
        )
        stats = {
            "work": result["online_used"],
            "lower": result["lower_bound"],
            "paid_cpu": paid["cpu_s"],
            "replay_cpu": validation["cpu_s"],
        }
        # An exhausted admission can leave a cheaper independently checked literal
        # while the last published grammar remains at the previous score.

        final = steps[-1]
        opening = [r for r in steps if not r["jobs"] and r["event"] == "commit"][-1]
        entry = dict(
            case=c,
            arm=arm,
            start=steps[0]["total"],
            admitted=opening["total"],
            opening=opening["witness_sha256"],
            end=audit["best_checked"]["TOTAL"],
            pending=int(result["pending"]),
            chart=result["grammar"]["total"],
            jobs=final["jobs"],
            stop=result["stop"],
            scans=len(scans),
            status=scans[-1]["status"] if scans else "none",
            scan=charge,
            reused=sum(r.get("reused", 0) for r in scans),
            hits=sum(r.get("bank_hits", 0) for r in scans),
            **stats,
        )
        print(
            c,
            arm,
            entry["admitted"],
            entry["end"],
            entry["jobs"],
            entry["scan"],
            entry["work"],
            entry["status"],
            flush=True,
        )
        return entry

    rows = lanes([(c, a) for c in cases for a in MENU], cpus, buy)
    for c in cases:
        require(len({r["start"] for r in rows if r["case"] == c}) == 1, "basis")
    table(base / "outcomes.tsv", rows, check=check or (base / "outcomes.tsv").exists())
    for arm in MENU:
        print(
            arm,
            {
                k: sum(r[k] for r in rows if r["arm"] == arm)
                for k in (
                    "start",
                    "admitted",
                    "end",
                    "jobs",
                    "scan",
                    "work",
                    "reused",
                    "hits",
                )
            },
        )


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("study", type=Path)
    cli.add_argument("--cpus", default="0,3,4")
    cli.add_argument("--check", action="store_true")
    args = cli.parse_args()
    run(args.study.resolve(), [int(cpu) for cpu in args.cpus.split(",")], args.check)
