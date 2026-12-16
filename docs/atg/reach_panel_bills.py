"""Split intermediate donor charges from the cost of checking each later proof."""

import argparse
from pathlib import Path

from construct_panel_donors import seal
from frontier_actions import digest, ledger, read, require, table
from reach_panel_child import SELECTORS
from reach_panel_runs import pin
from survive_predict import read_rows


def measure(root, receipt):
    require(digest(root / "check.stdout") == receipt, "different receipt")
    result = read(root / "run/RESULT.json")
    proofs = [p for p in ledger(root / "run") if p["event"] == "proof"]
    require(
        sum(p["verify_work"] for p in proofs) == result["fresh_verify_work"]
        and sum(p["work"] + p["guide_work"] for p in proofs)
        == result["fresh_proof_work"],
        "unmatched proof costs",
    )
    return {
        "proof": result["fresh_proof_work"],
        "verification": result["fresh_verify_work"],
        "initial_verify": proofs[0]["verify_work"] if proofs else 0,
        "later_verify": sum(p["verify_work"] for p in proofs[1:]),
    }


def main(q, check):
    root = q / "panel/child"
    pin(root / "grade.json")
    trials = {
        (r["case"], r["parent"]): r["trial"] for r in read_rows(root / "pairs.tsv")
    }
    costs = {}
    for pair in read_rows(root / "comparisons.tsv"):
        c, p = pair["case"], pair["parent"]
        arm = measure(root.parent / "branches" / c / p, pair["pair_receipt"])
        strict = measure(root / c / trials[c, p], pair["ablation_receipt"])
        costs[c, p] = {
            "case": c,
            "parent": p,
            "work": int(pair["work"]),
            "proposal_phase": int(pair["work0"]),
            "productive": int(pair["producer_work"]),
            **{k: strict[k] - arm[k] for k in arm},
        }
    outputs = []
    for m in SELECTORS:
        rows = [
            costs[r["case"], r["search4"]]
            for r in read_rows(q / "spectral/decisions.tsv")
            if r["model"] == m and r["search4"] != "ordinary"
        ]
        outputs.append(
            {
                "selector": m,
                "n": len(rows),
                **{
                    k: sum(r[k] for r in rows)
                    for k in rows[0]
                    if k not in ("case", "parent")
                },
                "cheaper": sum(r["work"] > 0 for r in rows),
                "dearer": sum(r["work"] < 0 for r in rows),
                "without_verify": sum(r["work"] - r["verification"] for r in rows),
            }
        )
    files = [root / "grade.json", Path(__file__)]
    for name, data in (("costs", list(costs.values())), ("bills", outputs)):
        path = root / (name + ".tsv")
        table(path, data, check=check or path.exists())
        files.append(path)
    seal(root / "bills.json", files, check)


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("archive", type=Path)
    cli.add_argument("--check", action="store_true")
    args = cli.parse_args()
    main(args.archive.resolve(), args.check)
