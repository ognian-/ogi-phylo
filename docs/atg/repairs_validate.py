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
    installed = study / "release/install/share/larch3/larch3_joint_replay.py"
    spec = importlib.util.spec_from_file_location("joint", installed)
    joint = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(joint)
    result = {"helper": hashlib.sha256(installed.read_bytes()).hexdigest()}
    for group in ("rights", "signal", "panel", "fan", "continuation", "horizon"):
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
        require(counts["calls"] > 0, "missing " + group)
        result[group] = counts
    for k in (0, 4, 32):
        root = study / "fan" / f"k{k}"
        events = [
            json.loads(line)
            for line in (root / "LEDGER.jsonl").read_bytes().splitlines()
        ]
        offers = [r for r in events if r["event"] == "construct"]
        admissions = [r for r in events if r["event"] == "commit"]
        expected = [14229] if k == 4 else [14229, 14228, 14227]
        require(
            [r["start"] for r in offers] == expected
            and [r["terminal"] for r in offers] == expected[1:] + expected[-1:]
            and [r["both"] for r in offers] == [True] * (len(expected) - 1) + [False]
            and [r["total"] for r in admissions] == expected
            and offers[0]["refinements"] == 88,
            "d4 shared reconnection mismatch",
        )
        result[f"k{k}"] = {
            "work": sum(r["work"] for r in offers),
            "evaluations": sum(r["evaluated"] for r in offers),
            "prices": expected,
        }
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
