"""Public seed, independent SHA-256 rankings within founder, no use of model outputs."""

import argparse
import hashlib
from collections import defaultdict
from pathlib import Path
from unittest.mock import patch

import reach_panel_runs as previous
from active_panel_plan import SEED
from active_panel_runs import cohort
from construct_panel_donors import seal
from frontier_actions import digest, read, require, table
from survive_predict import read_rows


def ticket(case, parent):
    return hashlib.sha256(f"{SEED}|{case}|{parent}".encode()).hexdigest()


def draw(keys):
    grouped = defaultdict(set)
    for case, parent in keys:
        require(parent not in grouped[case], "duplicate parent")
        grouped[case].add(parent)
    for case, ids in sorted(grouped.items()):
        rank = sorted((ticket(case, parent), parent) for parent in ids)
        for i, (value, parent) in enumerate(rank, 1):
            yield {
                "case": case,
                "parent": parent,
                "ticket": value,
                "rank": i,
                "eligible": len(ids),
                "sampled": int(i <= 2),
            }


def proposals(u, specs, check):
    root = u / "panel"
    menu = u / "temporal/menu.json"
    previous.pin(menu)
    f = u / "temporal/fresh/parents.tsv"
    require(read(menu)[str(f)] == digest(f), "changed menu")
    rows = read_rows(f)
    with patch.multiple(previous, SEED=SEED, CONTROLS=()):
        pairs = previous.menus(rows, specs)
    index = {(s["case"], r["parent"]): (s, r) for s, r in pairs}
    ranking = list(draw(index))
    selected = sorted((r["case"], r["parent"]) for r in ranking if r["sampled"])
    files = [
        root / "plan.json",
        menu,
        f,
        Path(__file__),
        Path(previous.__file__),
        Path(__file__).with_name("memory_panel_plan.py"),
    ]
    for name, batch in (
        ("draw", ranking),
        ("sample", [{"case": c, "parent": p} for c, p in selected]),
    ):
        path = root / (name + ".tsv")
        table(path, batch, check=check or path.exists())
        files.append(path)
    seal(root / "sample.json", files, check)
    return [index[k] for k in selected]


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("archive", type=Path)
    cli.add_argument("--check", action="store_true")
    args = cli.parse_args()
    u = args.archive.resolve()
    roster, _ = cohort(u)
    samples = proposals(u, roster, args.check)
    print(len(samples), digest(u / "panel/sample.json"))
