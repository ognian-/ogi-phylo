"""Probe intermediate proof limits after the larger, failed purchases."""

import argparse
from pathlib import Path
from unittest.mock import patch

import cursors_panel_ladder as ladder
from construct_panel_donors import seal
from frontier_actions import require, table
from geo_actions import affinity
from reach_panel_runs import pin
from survive_predict import read_rows

STAGES = ((256_000, 2_000_000), (384_000, 4_000_000), (512_000, 8_000_000))


def run(w, cpus, check):
    root = w / "panel/intermediate"
    root.mkdir(exist_ok=True)
    live = w / "panel/live"
    lock = w / "panel/ladder/summary.json"
    pin(lock)
    seal(root / "lock.json", [lock, Path(__file__), Path(ladder.__file__)], check)
    specs = {r["case"]: r for r in read_rows(w / "panel/roster.tsv")}
    winners = {r["witness"]: r for r in read_rows(live / "calls.tsv")}
    rows = [
        r
        for r in read_rows(live / "results.tsv")
        if r["method"] == "linear" and int(r["defer"])
    ]
    earlier = read_rows(w / "panel/ladder/results.tsv")
    require(
        all(not int(r["verified"]) for r in earlier), "requires failed first ladder"
    )
    spent = {r["case"]: int(r["spent"]) for r in earlier if r["rung"] == "2"}

    def task(r, cpu):
        c = r["case"]
        allowances = iter(STAGES)

        def budgets(limit, step, defer):
            p, v = next(allowances)
            return p, v, v

        with patch.object(ladder.engine, "allowances", budgets):
            return ladder.pay(
                w, root, specs[c], winners[r["witness"]], r, spent[c], cpu, check
            )

    require(len(cpus) == 1, "one sequential diagnostic")
    with patch.object(ladder, "STAGES", STAGES):
        data = [r for batch in ladder.lanes(rows, cpus, task) for r in batch]
    path = root / "results.tsv"
    table(path, data, check=check or path.exists())
    seal(root / "summary.json", [root / "lock.json", path], check)
    for i, stage in enumerate(STAGES):
        rr = [r for r in data if r["rung"] == i + 1]
        print(
            stage,
            {
                k: sum(r[k] for r in rr)
                for k in ("lower", "verified", "kept", "work", "spent")
            },
            max(r["spent"] for r in rr),
        )


if __name__ == "__main__":
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("q", type=Path)
    p.add_argument("--check", action="store_true")
    p.add_argument("--cpus", default="1")
    args = p.parse_args()
    run(args.q.resolve(), affinity(args.cpus), args.check)
