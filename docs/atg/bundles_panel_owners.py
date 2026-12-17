"""Measure the proof endpoints still available only through discarded prefixes."""

import argparse
from pathlib import Path

from construct_panel_donors import seal
from frontier_actions import digest, require, table
from reach_panel_runs import pin
from survive_predict import read_rows


def main(q, check):
    root = q / "panel"
    pin(root / "grade.json")
    prices = {
        (r["case"], r["arm"]): r["proof8"] for r in read_rows(root / "history.tsv")
    }
    out = []
    for r in read_rows(root / "results.tsv"):
        if not int(r["dropped_owner"]):
            continue
        overlap = [prices[r["case"], arm] for arm in r["continuation"].split(",")]
        lower = max(int(o or 0) for o in overlap)
        retained = int(r["lower"])
        require(retained >= lower, "lost owner")
        out.append(
            {
                "case": r["case"],
                "method": r["method"],
                "continuation": r["continuation"],
                "retained": retained,
                "surviving": lower or "",
                "lost": int(not lower),
                "gain_known": retained - lower if lower else 0,
                "proof": r["proof"],
                "proof_sha": digest(Path(r["proof"])),
            }
        )
    target = root / "owners.tsv"
    table(target, out, check=check or target.exists())
    seal(root / "owners.json", [Path(__file__), target, root / "grade.json"], check)


if __name__ == "__main__":
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("q", type=Path)
    p.add_argument("--check", action="store_true")
    a = p.parse_args()
    main(a.q.resolve(), a.check)
