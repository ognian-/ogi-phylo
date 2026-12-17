"""Explore sensitivity to measured offline menu and Python nomination costs."""

import argparse
from pathlib import Path

from alternatives_rights_grade import CAPS, METHODS, last, path_events
from alternatives_rights_race import read_rows, setup, table, verify_pins


def run(archive, check):
    root = archive / "rights"
    verify_pins(root / "grade/audit.json")
    times = {
        r["case"]: int(r["process_ns"]) for r in read_rows(archive / "paired/cost.tsv")
    }
    for row in read_rows(root / "timings.tsv"):
        times[row["case"]] += int(row["total_ns"])
    initial, broad, stages, candidates = setup(archive)
    results = []
    for method in METHODS:
        rows = []
        for c, arms in candidates.items():
            q = arms[method]
            stage = [
                (f"job{n}", rows_n[c, q["branch"]]) for n, rows_n in stages.items()
            ]
            points = path_events(
                [("initial", initial[c]), ("broad", broad[c]), *stage],
                int(q["producer_work"]),
            )
            # 12.5 M units per CPU second. Add only unmetered planning.
            common = round(times[c] / 80)
            screen = (
                round(float(q["producer_cpu"]) * 12_500_000)
                if method == "spectral"
                else 0
            )
            for p in points:
                if p["phase"] != "initial":
                    p["paid"] += common
                if p["phase"].startswith("job"):
                    p["paid"] += screen
            rows.append(points)
        for cap in CAPS:
            cuts = [last(points, cap * 1_000_000) for points in rows]
            results.append(
                {
                    "method": method,
                    "cap_m": cap,
                    "score": sum(r["score"] for r in cuts),
                    "verified": sum(bool(r["floor"]) for r in cuts),
                    "floor": sum(r["floor"] for r in cuts),
                }
            )
    path = root / "planning.tsv"
    table(path, results, check=check or path.exists())


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("archive", type=Path)
    cli.add_argument("--check", action="store_true")
    args = cli.parse_args()
    run(args.archive.resolve(), args.check)
