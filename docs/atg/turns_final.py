"""Reprice the ten held terminal winners with one native budget and one resident grammar."""

import argparse
import sys
from pathlib import Path

from construct_panel_donors import call, seal
from frontier_actions import digest, ledger, read, require, table
from survive_predict import read_rows


def content(file):
    # Each invocation stamps its wall clock and remaining deadline.
    return [
        word
        for word in file.read_text().split()
        if not word.startswith(("first_floor_ns=", "elapsed_ns=", "millis_limit="))
    ]


def measure(d, check):
    install = d / "release/install"
    binary = install / "bin/larch3"
    verifier = install / "share/larch3/larch3_joint_replay.py"
    roster = d / "panel/ladder/results.tsv"
    dest = d / "final"
    dest.mkdir(exist_ok=True)
    seal(dest / "lock.json", [Path(__file__), binary, verifier, roster], check)
    rows = read_rows(roster)
    cases = sorted({r["case"] for r in rows})
    require(len(cases) == 10, "held cases")
    results = []
    for case in cases:
        stages = [r for r in rows if r["case"] == case and int(r["primary"])]
        require([int(r["stage"]) for r in stages] == [1, 2, 3], "order")
        spec = stages[0]
        source = Path(spec["source"])
        opening = int(spec["spent"]) - int(spec["work"])
        allowance = 256_000_000 - opening
        plan = ",".join(f"{r['cap']}/{r['purse']}" for r in stages)
        folder = dest / case
        folder.mkdir(exist_ok=True)
        run = folder / "run"
        args = [
            binary,
            "joint",
            "--source",
            source,
            "--out",
            run,
            "--shared-grammar",
            "--unguided",
            "--online-work",
            allowance,
            "--online-release",
            "--rounds",
            0,
            "--final-proofs",
            plan,
        ]
        call(folder, args, 4, "solve", (0, 3), check)
        call(
            folder,
            [sys.executable, "-B", verifier, run, "--larch3", binary],
            4,
            "audit",
            (0,),
            check,
        )
        summary = read(run / "RESULT.json")
        checked = read(folder / "audit.stdout")
        attempts = [r for r in ledger(run) if r["event"] == "proof"]
        require(
            checked["source_file_sha256"] == digest(source)
            and summary["online_used"] <= allowance,
            "ownership or budget",
        )
        for r, a in zip(stages, attempts, strict=True):
            require(
                r["source"] == str(source)
                and a["verified"] == bool(int(r["verified"]))
                and int(r["lower"]) == (a["lower_bound"] or 0),
                "stage disagreement",
            )
            if a["verified"]:
                require(
                    content(Path(r["proof"])) == content(run / a["dir"] / "proof.txt"),
                    "receipt changed",
                )
        require(
            checked["lower_bound"] == int(stages[-1]["retained"])
            and checked["best_checked"]["TOTAL"] == int(spec["score"]),
            "endpoint",
        )
        results.append(
            {
                "case": case,
                "score": int(spec["score"]),
                "lower": checked["lower_bound"],
                "verified": len(summary["proofs"]),
                "charged_before": opening,
                "separate": sum(int(a["work"]) for a in stages),
                "resident": summary["online_used"],
                "peak": opening + summary["online_used"],
                "sha256": digest(run / "witness.pb"),
            }
        )
        print(results[-1], flush=True)
    table(dest / "results.tsv", results, check=check)
    print(
        {
            k: sum(r[k] for r in results)
            for k in ["score", "lower", "verified", "separate", "resident"]
        },
        max(r["peak"] for r in results),
    )


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("study", type=Path)
    cli.add_argument("--check", action="store_true")
    args = cli.parse_args()
    measure(args.study.resolve(), args.check)
