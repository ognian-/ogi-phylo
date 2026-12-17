"""Reconcile each imported grammar, all paid publication clocks and literal/proof owners."""

import argparse
from pathlib import Path

from bundles_panel_audit import detail
from construct_panel_donors import seal
from frontier_actions import digest, require, table
from preserve_panel_starts import ARMS, CASES
from reach_panel_runs import pin
from survive_predict import read_rows


def run(q, extended, check):
    root = q / "panel"
    prefix = read_rows(root / "prefix.tsv")
    specs = {r["case"]: r for r in read_rows(root / "roster.tsv")}
    later = {(c, a): [] for c in CASES for a in ARMS}
    paths = [
        root / "prefix.tsv",
        Path(__file__),
        Path(__file__).with_name("bundles_panel_audit.py"),
    ]
    for label in ["suffix", "long"] if extended else ["suffix"]:
        lock = root / (label + "-start.json")
        pin(lock)
        data = root / (label + ".tsv")
        paths.extend([lock, data])
        for r in read_rows(data):
            later[r["case"], r["arm"]].append(r)
    results = [
        detail(
            q,
            specs[r["case"]],
            r,
            later[r["case"], r["arm"]],
            extended and r["arm"] == "shared",
        )
        for r in prefix
    ]
    require(len(results) == len(CASES) * len(ARMS), "history coverage")
    for i, name in enumerate(("history", "segments", "checkpoints", "jobs")):
        path = root / (("long-" if extended else "") + name + ".tsv")
        data = (
            [r[0] for r in results]
            if not i
            else [item for group in results for item in group[i]]
        )
        if not check and not path.exists():
            temp = path.with_suffix(".part")
            table(temp, data)
            temp.rename(path)
        table(path, data, check=True)
        print(path.name, len(data), digest(path), flush=True)
        paths.append(path)
    seal(root / ("long-audit.json" if extended else "audit.json"), paths, check)


if __name__ == "__main__":
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("q", type=Path)
    p.add_argument("--long", action="store_true")
    p.add_argument("--check", action="store_true")
    a = p.parse_args()
    run(a.q.resolve(), a.long, a.check)
