"""Exploratory native replay with the post-launch paid quartet simulator."""

import argparse
from pathlib import Path

import numpy as np

from frontier_actions import digest, read, require, table
from next_policy import ALL, fingerprints, model
from next_policy_feedback import feedback, payload
from next_policy_grade import contrast, summarize
from next_policy_replay import evaluate
from survive_predict import read_rows


def exploratory(q, check):
    root = q / "policy/quartet"
    frozen = read(q / "policy/freeze.json")
    src = q / "paid/quartet"
    seal = read(src / "freeze.json")
    require(
        digest(src / "prices.npz") == seal["files"]["prices.npz"]
        and digest(q / "paid/freeze.json") == seal["inputs"]["freeze.json"],
        "different quartet forecast",
    )
    with (
        np.load(src / "prices.npz", allow_pickle=False) as prices,
        np.load(q / "paid/prices.npz", allow_pickle=False) as main,
    ):
        vals = prices["quartet_path"]
        require(
            np.array_equal(vals[..., :3], main["pure"][..., [0, 2, 4]])
            and np.array_equal(prices["weights"], main["weights"])
            and np.array_equal(prices["codes"], main["codes"]),
            "unaligned donor rows",
        )
        weights = np.rint(prices["weights"] * 120).astype(np.int64)
        require(
            np.all(weights.sum(1) == 120) and (weights > 0).all(), "changed weights"
        )
        require(
            np.array_equal(prices["quartet"], vals[..., -1]) and (vals >= 0).all(),
            "invalid forecast",
        )
        paths = np.rint(vals).astype(np.int64)
    tags = ("quartet", "quartet_full")
    cases = feedback(q, True)
    audit = []
    for i, (case, item, _, actual, proofs, slots, _, donor) in enumerate(cases):
        for j, a in enumerate(ALL):
            audit.append(
                {
                    "case": case,
                    "candidate_id": a,
                    "match6": int(paths[i, donor, j, 3] == actual[j, 3]),
                    "match8": int(paths[i, donor, j, 4] == actual[j, 4]),
                }
            )
        full = fingerprints(item)
        for tag in tags:
            for variant in ("slot", "plain"):
                folder = root / (tag + "-" + variant)
                if not check:
                    folder.mkdir(parents=True, exist_ok=True)
                observed = slots if variant == "slot" else np.zeros_like(slots)
                signal = full if variant == "slot" else np.zeros_like(full)
                binary = model(
                    paths[i], weights[i], frozen["costs"], item["paths"], signal
                )
                if tag == "quartet_full":
                    binary = binary.replace(
                        b"portfolio1 12 50 5 3\n", b"portfolio1 12 50 5 5\n", 1
                    )
                for ext, raw in (
                    (".model", binary),
                    (".feedback", payload(proofs, observed, actual).encode()),
                ):
                    file = folder / (case + ext)
                    if not check and not file.exists():
                        with file.open("xb") as f:
                            f.write(raw)
                    require(file.read_bytes() == raw, "different quartet inputs")
    exe = q / "final/install/bin/larch3"
    require(
        digest(exe) == read(q / "policy/replay.json")["binary"], "changed native policy"
    )
    allocations, logs, projected = evaluate(exe, root, cases, tags)
    groups = {}
    for r in allocations:
        groups.setdefault(r["policy"], []).append(r)
    totals = [summarize(k, v) for k, v in groups.items()]
    for r in read_rows(q / "policy/allocations.tsv"):
        if r["policy"].startswith("direct-"):
            groups.setdefault(r["policy"], []).append(
                {
                    k: v if k in ("case", "policy", "actions") else int(v or 0)
                    for k, v in r.items()
                }
            )
    index = np.random.default_rng(27092).integers(64, size=(5000, 64))
    pairs = []
    for tag in tags:
        for policy in ("bellman2", "greedy2", "bellman3", "bellman3i"):
            challenger = tag + "-slot-" + policy
            for key in (
                tag + "-plain-" + policy,
                tag + "-fixed_pair",
                "direct-slot-" + policy,
            ):
                pairs.append(contrast(groups, index, key, challenger))
    for label, rows in (
        ("matching", audit),
        ("receipts", logs),
        ("allocations", allocations),
        ("pilot", projected),
        ("summary", totals),
        ("paired", pairs),
    ):
        dest = root / (label + ".tsv")
        table(dest, rows, check=check or dest.exists())
    print(
        "matches at jobs 6 and 8",
        sum(r["match6"] for r in audit),
        sum(r["match8"] for r in audit),
    )
    print("policies", len(logs), pairs[0])


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("archive", type=Path)
    cli.add_argument("--check", action="store_true")
    args = cli.parse_args()
    exploratory(args.archive.resolve(), args.check)
