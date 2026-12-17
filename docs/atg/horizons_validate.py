"""Audit all study ledgers with the final installed replay helper.

Run the external native proof checks separately as described in each study.
"""

import argparse
import hashlib
import importlib.util
import json
from pathlib import Path

from construct_records import encode, require


def audit(study):
    installed = study / "release/final/share/larch3/larch3_joint_replay.py"
    spec = importlib.util.spec_from_file_location("joint", installed)
    joint = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(joint)
    result = {"helper": hashlib.sha256(installed.read_bytes()).hexdigest()}
    for group, expected in {
        "panel/rights": 239,
        "panel/live": 640,
        "panel/long/live": 640,
        "panel/boost": 949,
        "panel/boundary": 20,
        "dispatch/live": 640,
        "guard/rights": 239,
        "guard/live": 240,
        "guard/offer": 22,
        "guard/export": 120,
    }.items():
        counts = {"calls": 0, "proofs": 0, "attempts": 0, "commits": 0}
        for file in sorted((study / group).rglob("RESULT.json")):
            if json.loads(file.read_bytes()).get("controller") != "joint":
                continue
            with joint.directory(file.parent) as run:
                summary, verified, _, commits, _ = joint.records(run)
                joint.identity(summary)
            counts["calls"] += 1
            counts["proofs"] += len(verified)
            counts["attempts"] += summary["attempts"]
            counts["commits"] += commits
        require(
            counts["calls"] == expected,
            "coverage " + group + " " + str(counts["calls"]),
        )
        result[group] = counts
    return encode(result)


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("study", type=Path)
    cli.add_argument("--check", action="store_true")
    args = cli.parse_args()
    output = args.study / "release/ledgers.json"
    data = audit(args.study)
    if args.check:
        require(output.read_bytes() == data, "ledger coverage mismatch")
    else:
        with output.open("xb") as stream:
            stream.write(data)
    print(data.decode())
