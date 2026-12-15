"""Audit complementary proof owners across a fully evaluated intervention slate.

Replays at most two prior receipts per founder. This is retrospective.
Every contributing job must already have been evaluated and verified.
"""

import argparse
import csv
import json
import sys
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

from directed_report import write
from directed_trials import digest, invoke, read, save
from qualify_joint import require


def reconcile(folder, plan, case, rows):
    root, branch = folder / "runs", folder / "portfolio" / case
    lower = max(int(r["lower_bound"]) for r in rows)
    upper = min(int(r["upper_bound"]) for r in rows)
    gap = min(int(r["gap"]) for r in rows)
    best = min(rows, key=lambda r: (int(r["gap"]), r["key"]))
    lo = (
        best
        if int(best["lower_bound"]) == lower
        else next(r for r in rows if int(r["lower_bound"]) == lower)
    )
    hi = (
        best
        if int(best["upper_bound"]) == upper
        else next(r for r in rows if int(r["upper_bound"]) == upper)
    )
    basis = set()
    prior = []
    for r, side in ((lo, "lower"), (hi, "upper")):
        d = root / r["key"]
        result = read(d / "RESULT.json")
        check = read(d / "replay.json")
        basis.add((check["observations_sha256"], check["reference_sha256"]))
        name = result[side + "_proof"]
        proof = next(p for p in check["evidence"] if p["dir"] == name)
        require(
            proof[side + "_bound"] == int(r[side + "_bound"])
            and proof["proof_sha256"] == digest(d / name / "proof.txt"),
            r["key"],
        )
        if str(d / name) not in prior:
            prior.append(str(d / name))
    require(len(basis) == 1, case)
    # Choose the winning literal as the bootstrap TREE. One unit of new
    # discovery cannot certify an endpoint, so only the priors can contribute.
    argv = [
        plan["install"]["exe"],
        "joint",
        "--shared-grammar",
        "--source",
        str(root / hi["key"] / "witness.pb"),
        "--out",
        str(branch),
        "--rounds",
        "0",
        "--proof-candidates",
        "0",
        "--proof-work",
        "1",
    ]
    for p in prior:
        argv.extend(["--prior", p])
    verify = [
        sys.executable,
        "-B",
        plan["legacy"]["helper"],
        str(branch),
        "--larch3",
        plan["legacy"]["exe"],
    ]
    if not branch.exists():
        _, stats = invoke(argv, (0, 3))
        save(branch / "solve.json", stats)
    if not (branch / "replay.json").exists():
        data, stats = invoke(verify, (0,))
        save(branch / "check.json", stats)
        save(branch / "replay.json", json.loads(data))
    result = read(branch / "replay.json")
    require(
        read(branch / "solve.json")["argv"] == argv
        and read(branch / "check.json")["argv"][1:] == verify[1:],
        case,
    )
    require(
        (result["observations_sha256"], result["reference_sha256"]) in basis
        and result["lower_bound"] == lower
        and result["upper_bound"] == upper,
        case,
    )
    with (branch / "LEDGER.jsonl").open() as stream:
        events = [
            e
            for e in map(json.loads, stream)
            if e["event"] == "proof" and e["verified"]
        ]
    require(
        len(events) == len(prior) and all(e["reason"] == "prior" for e in events), case
    )
    return {
        "case": case,
        "jobs": len(rows),
        "lower_owner": lo["key"],
        "upper_owner": hi["key"],
        "lower": lower,
        "upper": upper,
        "lower_range": lower - min(int(r["lower_bound"]) for r in rows),
        "best_gap": gap,
        "gap": upper - lower,
        "saved": gap - (upper - lower),
        "prior_verify_work": sum(e["verify_work"] for e in events),
    }


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("folder", type=Path)
    parser.add_argument("--workers", type=int, default=5)
    folder = (args := parser.parse_args()).folder.resolve()
    plan = read(folder / "PLAN.json")
    by_case = {}
    with (folder / "jobs.tsv").open() as stream:
        for row in csv.DictReader(stream, delimiter="\t"):
            by_case.setdefault(row["key"].split("/")[0], []).append(row)
    require(
        sorted(r["key"] for group in by_case.values() for r in group)
        == sorted(plan["jobs"]),
        "unexpected menu",
    )
    (folder / "portfolio").mkdir(exist_ok=True)
    with ThreadPoolExecutor(args.workers) as pool:
        rows = list(
            pool.map(
                lambda case: reconcile(folder, plan, case, by_case[case]),
                sorted(by_case),
            )
        )
    write(folder / "portfolio.tsv", rows)
    print([r for r in rows if r["saved"]])


if __name__ == "__main__":
    main()
