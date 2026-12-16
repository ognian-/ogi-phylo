"""Price unchanged ternary checkpoints at the common proof cap."""

import argparse
import sys
from pathlib import Path

from construct_panel_admit import PROOF, VERIFY, costs
from construct_panel_donors import call, panels, seal
from construct_panel_snapshots import representatives, tree
from frontier_actions import digest, ledger, read, require, table
from geo_actions_grade import checked_tree, replay
from survive_predict import read_rows


def control(folder, install, row, cpu, check):
    exe = install / "bin/larch3"
    helper = install / "share/larch3/larch3_joint_replay.py"
    run = folder / "run"
    cmd = [
        exe,
        "joint",
        "--shared-grammar",
        "--source",
        row["source"],
        "--grammar-snapshot",
        row["snapshot"],
        "--out",
        run,
        "--unguided",
        "--rounds",
        "0",
        "--proof-candidates",
        "0",
        "--seconds",
        "60",
        "--proof-work",
        PROOF,
        "--verify-work",
        VERIFY,
    ]
    solve = call(folder, cmd, cpu, "solve", (0, 3), check)
    external = call(
        folder,
        [sys.executable, "-B", helper, run, "--larch3", exe],
        cpu,
        "check",
        (0,),
        check,
    )
    receipt = read(folder / "check.stdout")
    result = read(run / "RESULT.json")
    events = ledger(run)
    commits = [e for e in events if e["event"] == "commit"]
    proofs = replay(run, events, commits, result, receipt)
    snapshot = Path(row["snapshot"])
    best = receipt["best_checked"]
    total, ua = best["TOTAL"], best["actual_UA"]
    checked_tree(run / "witness.pb", tree(snapshot / "witness.pb")[1], total, ua)
    require(
        not result["pending"]
        and not result["searches"]
        and [e["reason"] for e in commits] == ["bootstrap"]
        and total == int(row["job4"]) == result["grammar"]["total"]
        and digest(snapshot / "COMMIT.txt") == digest(run / "import/COMMIT.txt")
        and digest(run / "import/witness.pb") == row["sha256"]
        and digest(Path(row["source"])) == digest(run / "source.pb"),
        "changed control",
    )
    empty = {"work": 0, "elapsed_ns": 0, "peak_bytes": 0}
    return {
        "case": row["case"],
        "candidate_id": row["candidate_id"],
        "mode": "unchanged",
        "score": total,
        "floor": receipt["lower_bound"],
        "upper": receipt["upper_bound"],
        "proofs": receipt["proofs"],
        "run": str(run),
        "receipt": digest(folder / "check.stdout"),
        **costs(run, empty, result, events, commits, proofs),
        "solve_cpu_s": solve["cpu_s"],
        "check_cpu_s": external["cpu_s"],
    }


def main(q, install, cpu, check):
    base = q / "panel"
    seal(
        base / "control.json",
        [
            Path(__file__),
            base / "admit.json",
            install / "bin/larch3",
            install / "share/larch3/larch3_joint_replay.py",
        ],
        check,
    )
    for prefix, path in panels(base):
        jobs = [
            row for row in representatives(read_rows(path)) if row["kind"] == "ternary"
        ]
        if jobs:
            out = base / (prefix + "controls.tsv")
            rows = [
                control(
                    base / (prefix + "controls") / r["case"] / r["candidate_id"],
                    install,
                    r,
                    cpu,
                    check,
                )
                for r in jobs
            ]
            table(out, rows, check=check or out.exists())
            print(out, len(rows), digest(out))


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("archive", type=Path)
    cli.add_argument("--install", required=True, type=Path)
    cli.add_argument("--cpu", type=int, required=True)
    cli.add_argument("--check", action="store_true")
    args = cli.parse_args()
    main(args.archive.resolve(), args.install.resolve(), args.cpu, args.check)
