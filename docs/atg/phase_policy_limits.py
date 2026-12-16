"""What can one branch establish on each fully observed twelve-action menu?"""

import argparse
from pathlib import Path

from frontier_actions import digest, read, require, table
from next_policy_feedback import lookup
from phase_policy import ALL, CASES
from phase_policy_fit import LEDGER
from survive_predict import read_rows


def limits(q, check):
    root = q / "policy"
    ledger = q / LEDGER
    report = read(root / "replay.json")
    file = root / "allocations.tsv"
    require(
        report["inputs"][str(ledger)] == digest(ledger)
        and report["outputs"][file.name] == digest(file),
        "changed outcomes",
    )
    branches = lookup(ledger)
    results = {(r["case"], r["policy"]): r for r in read_rows(file)}
    rows = []
    for case in CASES:
        menu = [branches[case, a] for a in ALL]
        low = min(int(r["literal"]) for r in menu)
        winners = {r["candidate_id"] for r in menu if int(r["literal"]) == low}
        proved = {r["candidate_id"]: int(r["floor"]) for r in menu if r["floor"]}
        best = max(proved.values(), default=None)
        strongest = {a for a, v in proved.items() if v == best}
        paired = winners & strongest
        joint = results[case, "spectral-bellman2"]
        insured = results[case, "spectral-bellman3i"]
        paid = set(joint["actions"].split(","))
        added = set(insured["actions"].split(",")) - paid
        rows.append(
            {
                "case": case,
                "best_score": low,
                "best_lower": best,
                "score_actions": len(winners),
                "proof_actions": len(proved),
                "positive_endpoints": len(set(proved.values())),
                "both_actions": len(paired),
                "paired": ",".join(sorted(paired)),
                "category": "unavailable"
                if not strongest
                else "one"
                if paired
                else "two",
                "joint_actions": joint["actions"],
                "joint_both": int(bool(paid & paired)),
                "joint_distinct": int(
                    bool(paid & winners and paid & strongest and not paid & paired)
                ),
                "insurance_added": ",".join(sorted(added)),
                "insurance_recovered": int(
                    not joint["lower"] and bool(insured["lower"])
                ),
            }
        )
    output = root / "limits.tsv"
    table(output, rows, check=check or output.exists())
    for k in ("one", "two", "unavailable"):
        group = [r for r in rows if r["category"] == k]
        print(
            k,
            len(group),
            *[
                sum(r[c] for r in group)
                for c in ("joint_both", "joint_distinct", "insurance_recovered")
            ],
        )


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("archive", type=Path)
    cli.add_argument("--check", action="store_true")
    args = cli.parse_args()
    limits(args.archive.resolve(), args.check)
