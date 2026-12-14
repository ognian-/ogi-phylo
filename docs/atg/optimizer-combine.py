"""Exploratory composition of independently proposed strict edits on a frozen TREE.

Use only research receipts against the same immutable founder. Local changes are
regraded before composition. The sum of the deltas is diagnostic, never a proof.
"""

import argparse
import json
import sys
from pathlib import Path
from time import monotonic

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT))
from tools.larch3_shared import adaptive_pairs as paid
from tools.larch3_shared import worker


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("binary", type=Path)
    parser.add_argument("out", type=Path)
    parser.add_argument("reports", nargs="+", type=Path)
    parser.add_argument("--cpu", type=int, required=True)
    parser.add_argument(
        "--nested",
        action="store_true",
        help="permit disjoint production slots inside other intact atoms",
    )
    parser.add_argument(
        "--portfolio",
        choices=("best-and-repairs", "paid", "all"),
        default="best-and-repairs",
    )
    parser.add_argument("--seconds", type=float, default=180)
    args = parser.parse_args()
    args.out.mkdir(parents=True)
    start = monotonic()
    stop = start + args.seconds
    inputs = [json.loads(p.read_bytes()) for p in args.reports]
    founder = inputs[0]["basis"]
    meter = paid.Meter(100_000_000, stop, 2 << 30)
    tree = paid.Tree(founder, meter)
    profiles = paid.Profiles(tree)
    quotes = []
    for job in inputs:
        if job["basis"] != founder:
            raise ValueError("founder mismatch")
        if args.portfolio == "best-and-repairs" and job.get("candidate"):
            quotes.append(job["candidate"])
        for level in job["depths"]:
            if args.portfolio != "best-and-repairs":
                if level["strict"] and "paid_wins" not in level:
                    raise ValueError("no paid portfolio was saved")
                if level.get("paid_strict", 0) > len(level.get("paid_wins", [])):
                    raise ValueError("truncated paid portfolio")
                quotes.extend(level.get("paid_wins", []))
            if args.portfolio != "paid":
                if args.portfolio == "all" and level.get("repair_strict", 0) > len(
                    level.get("repair_wins", [])
                ):
                    raise ValueError("truncated replacement portfolio")
                quotes.extend(level.get("repair_wins", []))

    selected = []
    occupied = set()
    for offer in sorted(
        quotes,
        key=lambda x: (
            x["delta"],
            sum(max(0, d) for d in x["original_deltas"].values()),
        ),
    ):
        host = offer["carrier"]
        region = [host]
        if args.nested:
            region.extend(offer["released"])
            meter.add("regions", len(region))
        else:
            for node in region:
                meter.add("regions")
                region.extend(tree.children[node])
        if not occupied.isdisjoint(region):
            continue
        atoms, rows, debit = paid.prepare(
            tree, profiles, host, offer["released"], offer["debit"]
        )

        def local(branch, atoms=atoms):
            return (
                atoms.index(branch)
                if type(branch) is int
                else tuple(local(k, atoms) for k in branch)
            )

        delta = paid.quote_layout(
            local(offer["shape"]), rows, len(atoms), meter, "recheck"
        )
        if debit != offer["debit"] or delta != {
            int(k): v for k, v in offer["original_deltas"].items()
        }:
            raise ValueError("local price mismatch")
        if sum(delta.values()) != offer["delta"] or offer["delta"] >= 0:
            raise ValueError("expected a strict offer")
        occupied.update(region)
        selected.append(offer)
    if not selected:
        raise ValueError("no strict offer")
    candidate = args.out / "candidate.pb"
    paid.emit(tree, selected, candidate)
    result = paid.verify_tree(
        args.binary,
        candidate,
        args.out / "verify",
        cpus=(args.cpu,),
        seconds=stop - monotonic(),
        memory_bytes=6 << 30,
    )
    if not result.get("score"):
        raise ValueError("native verification failed")
    witness = paid.Tree(result["witness"], meter)
    if (
        not witness.compatible(tree)
        or witness.actual_ua != result["score"]["actual_UA"]
        or witness.total != result["score"]["TOTAL"]
    ):
        raise ValueError("original observations or reported score mismatch")
    paid.Profiles(witness)
    evidence = {
        "nested": args.nested,
        "portfolio": args.portfolio,
        "reports": [worker.pin(p) for p in args.reports],
        "founder": founder,
        "selected": selected,
        "observations": len(tree.originals),
        "columns": len(tree.sequence),
        "verified": result["receipt"],
        "witness": result["witness"],
        "work": meter.spent,
        "operations": dict(meter.operations),
        "projected": tree.total + sum(q["delta"] for q in selected),
        "actual": result["score"],
        "elapsed_s": monotonic() - start,
    }
    worker.write(args.out / "COMBINATION.json", evidence)
    print(
        "carriers",
        [r["carrier"] for r in selected],
        "additive",
        evidence["projected"],
        "actual",
        result["score"],
    )


if __name__ == "__main__":
    main()
