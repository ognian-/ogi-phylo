"""A post hoc, cheaper pair of final attempts on the same ten unresolved winners."""

import argparse
import sys
from pathlib import Path

from construct_panel_donors import call, seal
from frontier_actions import digest, ledger, read, require, table
from survive_predict import read_rows
from turns_final import content


def compare(d, check):
    install = d / "release/install"
    binary = install / "bin/larch3"
    verifier = install / "share/larch3/larch3_joint_replay.py"
    roster = d / "panel/ladder/results.tsv"
    long = d / "final/results.tsv"
    dest = d / "compact"
    dest.mkdir(exist_ok=True)
    seal(
        dest / "lock.json",
        [
            Path(__file__),
            Path(__file__).with_name("turns_final.py"),
            binary,
            verifier,
            roster,
            long,
        ],
        check,
    )
    stages = read_rows(roster)
    results = []
    for row in read_rows(long):
        name = row["case"]
        trials = [
            r
            for r in stages
            if r["case"] == name
            and r["purse"] == "1000000"
            and r["cap"] in ("128000", "256000")
        ]
        require([r["cap"] for r in trials] == ["128000", "256000"], "cross")
        source = Path(trials[0]["source"])
        opening = int(row["charged_before"])
        folder = dest / name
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
            256_000_000 - opening,
            "--online-release",
            "--rounds",
            0,
            "--final-proofs",
            "128000/1000000,256000/1000000",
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
        attempts = [a for a in ledger(run) if a["event"] == "proof"]
        for a, r in zip(attempts, trials, strict=True):
            require(
                r["source"] == str(source)
                and a["verified"] == bool(int(r["verified"])),
                "attempt",
            )
            if a["verified"]:
                require(
                    content(Path(r["proof"])) == content(run / a["dir"] / "proof.txt"),
                    "claim",
                )
        checked = read(folder / "audit.stdout")
        work = read(run / "RESULT.json")["online_used"]
        require(
            checked["lower_bound"] == int(row["lower"])
            and checked["best_checked"]["TOTAL"] == int(row["score"])
            and digest(run / "witness.pb") == row["sha256"]
            and checked["source_file_sha256"] == digest(source)
            and opening + work <= 256_000_000,
            "changed endpoint or budget",
        )
        results.append(
            {
                "case": name,
                "separate": sum(int(r["work"]) for r in trials),
                "full": int(row["resident"]),
                "compact": work,
                "verified": checked["proofs"],
                "peak": opening + work,
            }
        )
    require(len(results) == 10, "missing comparisons")
    table(dest / "results.tsv", results, check=check)
    print(
        {
            k: sum(r[k] for r in results)
            for k in ("separate", "full", "compact", "verified")
        },
        max(r["peak"] for r in results),
    )


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("study", type=Path)
    cli.add_argument("--check", action="store_true")
    args = cli.parse_args()
    compare(args.study.resolve(), args.check)
