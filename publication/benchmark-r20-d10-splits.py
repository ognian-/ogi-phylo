#!/usr/bin/env python3
"""Check pass-224 d10 split diagnostics against their exact parent and independent replay."""

import csv
import hashlib
import json
from pathlib import Path
import sys


def digest(path):
    with path.open("rb") as stream:
        return hashlib.file_digest(stream, "sha256").hexdigest()


def require(test, path, what):
    if not test:
        raise ValueError(f"{path} failed {what}")


def main(root):
    writer = csv.writer(sys.stdout, delimiter="\t", lineterminator="\n")
    writer.writerow(("source target rows initial_rows policy work nodes leaves pivots trials trial_work "
                     "retained_closed repairs limited timed_out survived verified_gain issued total_call_work "
                     "internal_verify external_verify full_sha256 initial_sha256 proof_sha256").split())
    for arm, seed in (("founder", root / "public/cold/d10/solution/step-12"),
                      ("warm", root / "d10/pivot-public/run")):
        parent = json.loads((seed / "RESULT.json").read_bytes())
        require(parent["discovery"]["snapshot_pass"] == 224, seed, "pass")
        hashes = None
        for mode in ("splits", "close"):
            path = root / f"diagnostic-{mode}" / arm
            result = json.loads((path / "result.json").read_bytes())
            checked = json.loads((path / "verified.json").read_bytes())
            for key in ("verified", "lower_bound", "upper_bound", "actual_ua", "source_sha256",
                        "proof_sha256", "observations_sha256", "reference_sha256"):
                require(checked[key] == result[key], path, key)
            require(checked["verified"] and checked["upper_bound"] == 629 and not checked["actual_ua"],
                    path, "replay")
            require(result["source_sha256"] == digest(seed / "source.pb") and
                    result["prior_proof_sha256"] == digest(seed / "proof.txt") and
                    result["proof_sha256"] == digest(path / "run/proof.txt"), path, "parent or result")
            d = result["discovery"]
            bank = d["fixed_bank"]
            require(d["restored"] and bank["ready"] and bank["target"] == parent["lower_bound"],
                    path, "restored target")
            key = bank["full_sha256"], bank["initial_sha256"]
            require(hashes is None or hashes == key, path, "common bank")
            hashes = key
            prefix = arm, bank["target"], bank["rows"], bank["initial_rows"]
            suffix = (result["lower_bound"], result["work"], result["verify_work"],
                      checked["verify_work"], *key, result["proof_sha256"])
            if mode == "splits":
                comparison = d["comparison"]
                require(comparison["attempted"] == len(comparison["arms"]) == 5, path, "panel")
                for name, row in comparison["arms"].items():
                    require(row["started"] and row["initial_sha256"] == key[1] and
                            row["work"] <= comparison["branch_limit"], path, name)
                    require(not row["candidate"] or row["verified"], path, "split proof")
                    writer.writerow((*prefix, name, row["work"], row["tree_nodes"], row["leaves"],
                                     row["pivots"], row["trials"], row["trial_work"], row["retained_closed"],
                                     row["repairs"], row["limited"], row["timed_out"], row["survived"],
                                     row["verified"], *suffix))
            else:
                trial = d["strong"]
                writer.writerow((*prefix, "close", d["branch_work"], d["branch_nodes"], d["branch_leaves"],
                                 d["branch_pivots"], trial["trials"], trial["trial_work"], trial["retained_closed"],
                                 d["branch_repairs"], d["limited"], d["branch_timeout"], bool(d["survivors"]),
                                 d["branch_proved"], *suffix))


if __name__ == "__main__":
    if len(sys.argv) != 2:
        sys.exit(f"usage: {sys.argv[0]} ARCHIVE")
    main(Path(sys.argv[1]))
