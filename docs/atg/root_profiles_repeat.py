"""Diagnostic control after root_profiles.py. Replay one fixed request four times."""

import argparse
import csv
import io
import json
import subprocess
from pathlib import Path

from root_profiles import ROOT, direct_pins, history, inspect, require, sha, write_table


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("session", type=Path)
    parser.add_argument(
        "--archive", type=Path, default=ROOT.parent / "ogi-phylo-results"
    )
    parser.add_argument("--cpu", type=int, required=True)
    args = parser.parse_args()
    parent = args.session.resolve()
    exe = parent / "profile_replay"
    build = json.loads((parent / "build.json").read_text())
    require(sha(exe) == build["driver_sha"], "unmatched driver")
    directory = parent / "repeat"
    directory.mkdir()
    entry = history(args.archive, "Startmat")[0]
    with (parent / "Startmat/fresh/verified.tsv").open() as f:
        baseline = next(csv.DictReader(f, delimiter="\t"))
    require(baseline["generation"] == "0", "unexpected fresh control")
    args.prior = direct_pins(args.archive)
    command = ["taskset", "-c", str(args.cpu), str(exe), "check"]
    policies = ("local", "promote", "reuse", "reuse")
    for i in range(len(policies)):
        command.extend(
            [
                str(args.archive / entry["source"]),
                str(args.archive / entry["witness"]),
                "0",
                str(entry["input_total"] - 1),
                str(directory / str(i)),
            ]
        )
    (directory / "command.json").write_text(
        json.dumps(
            {
                "command": command,
                "script_sha": sha(Path(__file__)),
            },
            indent=2,
        )
        + "\n"
    )
    output = subprocess.run(command, capture_output=True, check=True, text=True).stdout
    (directory / "driver.tsv").write_text(output)
    rows = []
    for i, (policy, fields) in enumerate(
        zip(
            policies,
            csv.DictReader(io.StringIO(output), delimiter="\t"),
            strict=True,
        )
    ):
        row = {"arm": "check", "cpu": args.cpu, "case": "Startmat", "generation": 0}
        row.update({k: int(v) if k != "status" else v for k, v in fields.items()})
        inspect(args, entry, directory / str(i), row)
        require(
            row["policy"] == policy
            and row["age"] == i + 1
            and row["semantic_sha"] == baseline["semantic_sha"],
            "changed policy or request",
        )
        row["minus_fresh"] = row["bank_work"] - int(baseline["bank_work"])
        rows.append(row)
    write_table(directory / "verified.tsv", rows)
    print([r["minus_fresh"] for r in rows])


if __name__ == "__main__":
    main()
