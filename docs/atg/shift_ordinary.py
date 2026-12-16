"""Dispatch ordinary enrichment on ten pinned historical best witnesses."""

import argparse
import sys
from pathlib import Path

from construct_panel_donors import call, lanes, seal
from frontier_actions import digest, read, require
from geo_actions import affinity
from response_schedule import save
from survive_predict import read_rows

HISTORY = "atg-construct.Ds7nvgQZ"
INTERVALS = Path(__file__).with_name("construct_records_intervals.tsv")
SETTINGS = [
    "--shared-grammar",
    "--unguided",
    "--rounds",
    "2",
    "--slice-jobs",
    "2",
    "--seed",
    "788039",
    "--proof-candidates",
    "0",
    "--proof-work",
    "3000000",
    "--verify-work",
    "120000000",
    "--search-seconds",
    "16",
    "--seconds",
    "48",
]


def run_one(base, install, source, row, cpu, check):
    case = row["case"]
    folder = base / case
    run = folder / "run"
    exe = install / "bin/larch3"
    replay = install / "share/larch3/larch3_joint_replay.py"
    cmd = [exe, "joint", "--source", source, "--out", run, *SETTINGS]
    solve = call(folder, cmd, cpu, "solve", (0, 3, 2, 124), check)
    if solve["returncode"] in (0, 3):
        receipt = call(
            folder,
            [sys.executable, "-B", replay, run, "--larch3", exe],
            cpu,
            "check",
            (0,),
            check,
        )
        checked = read(folder / "check.stdout")
        for key in ("observations_sha256", "reference_sha256"):
            require(row[key] == checked[key], ("wrong basis", case, key))
        require(
            digest(run / "source.pb") == digest(source)
            and digest(run / "witness.pb") == checked["best_checked"]["file_sha256"],
            "changed tree",
        )
        print(
            case,
            checked["best_checked"]["TOTAL"],
            checked["lower_bound"],
            solve["cpu_s"],
            receipt["cpu_s"],
            flush=True,
        )
    else:
        print(case, "censored", solve["returncode"], flush=True)


def main(q, cpus, check):
    old = q.parent / HISTORY
    install = old / "sparse/install"
    base = q / "ordinary"
    base.mkdir(exist_ok=True)
    rows = read_rows(INTERVALS)
    require(
        [r["case"] for r in rows] == ["d" + str(i) for i in range(1, 11)],
        "historical roster",
    )
    sources = {r["case"]: old / "natural" / r["case"] / "run/witness.pb" for r in rows}
    files = [
        Path(__file__),
        INTERVALS,
        install / "bin/larch3",
        install / "share/larch3/larch3_joint_replay.py",
    ]
    for row in rows:
        path = sources[row["case"]]
        receipt = path.parent.parent / "replay.json"
        old_best = read(receipt)["best_checked"]
        require(
            digest(path) == old_best["file_sha256"]
            and old_best["TOTAL"] == int(row["upper"]),
            "historical owner",
        )
        files.extend((path, receipt))
    save(
        base / "plan.json",
        {
            "settings": SETTINGS,
            "input": "Each previous checked witness as a singleton source. No construction, contacts, proof steering or producer override. Retain all attempts including unsuccessful and incomplete runs.",
        },
        check,
    )
    seal(base / "start.json", [*files, base / "plan.json"], check)
    lanes(
        rows,
        cpus,
        lambda row, cpu: run_one(base, install, sources[row["case"]], row, cpu, check),
    )


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("archive", type=Path)
    cli.add_argument("--cpus", required=True)
    cli.add_argument("--check", action="store_true")
    args = cli.parse_args()
    main(args.archive.resolve(), affinity(args.cpus), args.check)
