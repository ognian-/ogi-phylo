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
    for group in ("rights", "signal", "panel", "repeat", "history"):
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
    controls = {}
    for policy in ("cold", "warm", "asym2", "asym4", "exact"):
        case = study / "repeat" / policy
        trace = [
            json.loads(line)
            for line in (case / "LEDGER.jsonl").read_bytes().splitlines()
        ]
        steps = [e for e in trace if e["event"] == "construct"]
        commits = [e for e in trace if e["event"] == "commit"]
        require(
            [e["total"] for e in commits] == [14229, 14228, 14227],
            "incorrect shared score",
        )
        require(
            [e["both"] for e in steps] == [True, True, False], "incorrect d4 movement"
        )
        if policy != "cold":
            require(all(e["bank_hits"] for e in steps[1:]), "lost d4 reuse")
        controls[policy] = {
            "hashes": [e["witness_sha256"] for e in commits],
            "prices": sum(e["evaluated"] for e in steps),
            "work": sum(e["work"] for e in steps),
            "hits": sum(e.get("bank_hits", 0) for e in steps),
            "reused": sum(e.get("reused", 0) for e in steps),
            "bytes": max(e.get("bank_bytes", 0) for e in steps),
        }
    for k in ("hashes", "prices"):
        require(controls["warm"][k] == controls["cold"][k], "changed selection")
    result["d4"] = controls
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
