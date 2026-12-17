"""Apply the chosen 128k terminal-only proof setting unchanged to the previous unbounded starts."""

import argparse
from pathlib import Path

from alternatives_panel_final import charge
from alternatives_panel_generate import OLD
from construct_panel_donors import seal
from frontier_actions import digest, require, table
from survive_predict import read_rows


def run(q, cpu, check):
    prev = q.parent / OLD
    base = q / "panel/rescue/prior"
    base.mkdir(exist_ok=True)
    roster = prev / "panel/roster.tsv"
    prior = prev / "reserve-residual/runs.tsv"
    winners = {r["case"]: r for r in read_rows(prior)}
    specs = [s for s in read_rows(roster) if not s["floor"]]
    require(len(specs) == 7, "historical selection")
    sources = {
        s["case"]: Path(winners[s["case"]]["tree"]) / "witness.pb" for s in specs
    }
    seal(
        base / "start.json",
        [
            Path(__file__),
            Path(__file__).with_name("alternatives_panel_final.py"),
            roster,
            prior,
            *sources.values(),
        ],
        check,
    )
    rows = []
    for spec in specs:
        c = spec["case"]
        r = winners[c]
        result = charge(
            q, base / c, spec, sources[c], int(r["score"]), 128000, cpu, check
        )
        rows.append(
            {
                **result,
                "prior_floor": r["lower"],
                "prior_work": r["work"],
                "prior_score": r["score"],
            }
        )
    path = base / "transfer.tsv"
    table(path, rows, check=check or path.exists())
    seal(base / "audit.json", [base / "start.json", path], check)
    print(path, digest(path))


if __name__ == "__main__":
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("q", type=Path)
    p.add_argument("--cpu", type=int, default=0)
    p.add_argument("--check", action="store_true")
    args = p.parse_args()
    run(args.q.resolve(), args.cpu, args.check)
