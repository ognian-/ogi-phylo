"""Audit the separate 64-founder confirmation without changing initial locks."""

import argparse
import json
from pathlib import Path
from unittest.mock import patch

import numpy as np

import next_policy
import next_policy_feedback as review
import next_policy_replay as runner
from frontier_actions import digest, read, require, table, write
from next_confirm_policy import SEED, TAGS
from next_policy_grade import contrast, summarize

POLICIES = ("bellman2", "greedy2", "bellman3i")
MAIN = "quartet_full-slot-bellman2"


def comparisons():
    for k in (
        "pure-slot-bellman2",
        "quartet_full-plain-bellman2",
        "quartet-slot-bellman2",
        "direct-slot-bellman2",
        "direct_full-slot-bellman2",
        "quartet_full-fixed_pair",
        "quartet_full-single",
        "quartet_full-slot-greedy2",
        "hold",
        "quoted",
    ):
        yield k, MAIN
    yield MAIN, "quartet_full-slot-bellman3i"
    for policy in POLICIES:
        for tag in TAGS:
            yield f"{tag}-plain-{policy}", f"{tag}-slot-{policy}"
        for mode in ("plain", "slot"):
            for a, b in (
                ("shuffle", "spectral"),
                ("raw", "spectral"),
                ("direct", "spectral"),
                ("direct", "quartet"),
                ("direct_full", "quartet_full"),
                ("pure", "quartet_full"),
            ):
                yield f"{a}-{mode}-{policy}", f"{b}-{mode}-{policy}"


def grade(archive, check):
    q = archive / "confirm"
    root = q / "policy"
    exe = archive / "final/install/bin/larch3"
    with (
        patch.object(next_policy, "SEED", SEED),
        patch.multiple(review, SEED=SEED, TAGS=TAGS),
    ):
        cases = review.feedback(q, check)
    with patch.object(runner, "POLICIES", POLICIES):
        rows, receipts, projected = runner.evaluate(exe, root, cases, TAGS)
    data = {}
    for r in rows:
        data.setdefault(r["policy"], []).append(r)
    totals = [summarize(k, v) for k, v in data.items()]
    rng = np.random.default_rng(27092).integers(64, size=(5000, 64))
    pairs = [contrast(data, rng, *key) for key in dict.fromkeys(comparisons())]
    print(pairs[0], flush=True)
    file = root / "receipts.jsonl"
    content = "".join(json.dumps(r, sort_keys=True) + "\n" for r in receipts)
    if not check and not file.exists():
        with file.open("x") as f:
            f.write(content)
    require(file.read_text() == content, "different receipts")
    outputs = [file, root / "observations.tsv"]
    for name, panel in (
        ("allocations", rows),
        ("summary", totals),
        ("paired", pairs),
        ("pilot", projected),
    ):
        dest = root / (name + ".tsv")
        table(dest, panel, check=check or dest.exists())
        outputs.append(dest)
    seal = root / "replay.json"
    stamp = {
        "binary": digest(exe),
        "inputs": {
            str(p): digest(p)
            for p in (
                root / "freeze.json",
                q / "slots/native.tsv",
                q / "schedule/producer/actions/held.tsv",
                q / "schedule/producer/start.json",
            )
        },
        "outputs": {f.name: digest(f) for f in outputs},
        "source": {
            k: digest(Path(__file__).with_name(k + ".py"))
            for k in (
                "next_confirm_grade",
                "next_policy_replay",
                "next_policy_choice",
                "next_policy_grade",
                "next_policy_feedback",
                "adapt_grade_branch",
            )
        },
    }
    if not check and not seal.exists():
        write(seal, stamp)
    require(read(seal) == stamp, "changed confirmation")
    print("verified", len(receipts), digest(seal))


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("archive", type=Path)
    cli.add_argument("--check", action="store_true")
    args = cli.parse_args()
    grade(args.archive.resolve(), args.check)
