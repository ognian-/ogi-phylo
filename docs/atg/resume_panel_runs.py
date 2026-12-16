"""Pay all seven matched continuations after the temporal forecast lock."""

import argparse
from pathlib import Path

import shift_policy_prefix as common
from construct_panel_donors import lanes, seal
from frontier_actions import digest, read, require, table
from geo_actions import affinity
from resume_panel import STUDY
from survive_predict import read_rows

CAP = 2_000_000_000


def dispatch(q, spec, mode, cpu, check):
    root = q / "active" / spec["case"] / mode
    args = ["--paths-after", "5"]
    if mode != "ordinary":
        args += ["--construct", mode, "--construct-work", str(CAP)]
    calls = common.dispatch(root, q / "active-build/install", spec, cpu, check, args, 4)
    receipt = read(root / "check.stdout")
    require(
        receipt["scope"] == "all_topologies"
        and receipt["reference_sha256"] == spec["reference"]
        and receipt["observations_sha256"] == spec["alignment"]
        and receipt["best_checked"]["file_sha256"] == digest(root / "run/witness.pb")
        and receipt["best_checked"]["TOTAL"] <= int(spec["admission"]),
        "branch replay",
    )
    return {
        "case": spec["case"],
        "method": mode,
        "receipt": digest(root / "check.stdout"),
        "ledger": digest(root / "run/LEDGER.jsonl"),
        "solver": calls[0]["cpu_s"],
        "replay": calls[1]["cpu_s"],
    }


def inputs(q, check):
    root = q / "active"
    install = q / "active-build/install"
    roster = q / "policy/roster.tsv"
    files = [
        root / "plan.json",
        roster,
        q / "panel/start.json",
        q / "policy/prefix.json",
        q / "spectral/freeze.json",
        q / "spectral/donors.tsv",
        install / "bin/larch3",
        install / "share/larch3/larch3_joint_replay.py",
        Path(__file__),
        Path(common.__file__),
    ]
    for lock in (q / "panel/start.json", q / "policy/prefix.json"):
        for name, value in read(lock).items():
            require(digest(Path(name)) == value, ("changed input", name))
    rows = read_rows(roster)
    require(
        len(rows) == len({r["case"] for r in rows}) == 64
        and read(root / "plan.json") == STUDY,
        "wrong sample",
    )
    seal(root / "launch.json", files, check)
    return [(spec, mode) for spec in rows for mode in STUDY["arms"]]


def main(q, cpus, check):
    jobs = inputs(q, check)
    records = lanes(jobs, cpus, lambda task, cpu: dispatch(q, *task, cpu, check))
    path = q / "active/calls.tsv"
    table(path, records, check=check or path.exists())
    print(path, len(records), digest(path))


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("archive", type=Path)
    cli.add_argument("--cpus", required=True)
    cli.add_argument("--check", action="store_true")
    args = cli.parse_args()
    main(args.archive.resolve(), affinity(args.cpus), args.check)
