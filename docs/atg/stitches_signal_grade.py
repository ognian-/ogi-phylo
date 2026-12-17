"""Summarize paired TBR histories and verify score and charge invariants."""

import json
from argparse import ArgumentParser
from pathlib import Path
from statistics import mean

from stitches_signal import digest, require, table
from survive_predict import read_rows


def grade(root, check):
    folder = root / "signal"
    rows = []
    for f in sorted(folder.glob("*/*/stats.json")):
        meta = json.loads(f.read_text())
        archive = f.parent
        require(digest(archive / "trace") == meta["trace"], "trace drift")
        response = read_rows(archive / "response.tsv")
        seen = read_rows(archive / "verified.tsv")
        require(len(seen) == meta["width"] * meta["depth"], "coverage")
        require(min(int(r["price"]) for r in seen) == meta["best"] == 629, "score")
        choices = read_rows(archive / "choices.tsv")
        require(
            all(digest(Path(r["path"])) == r["sha256"] for r in choices),
            "witness drift",
        )
        summary = {
            k: meta[k]
            for k in (
                "name",
                "seed",
                "policy",
                "cap",
                "width",
                "depth",
                "parents",
                "tested",
                "through",
                "replicas",
                "cpu",
            )
        }
        summary.update(
            {
                "retained": len(seen),
                "labels": len({r["delta"] for r in seen}),
                "min_price": min(int(r["price"]) for r in seen),
                "min_required_gap": min(int(r["hard"]) for r in seen),
                "min_E": min(int(r["E"]) for r in seen),
            }
        )
        for k in ["start", "reachable", "retained", "at629"]:
            summary["mean_" + k] = round(mean(int(r[k]) for r in response), 4)
        rows.append(summary)
    require(len(rows) == 35, "all searches")
    output = folder / "beam.tsv"
    table(output, rows, check=check or output.exists())
    print(
        "retained",
        sum(r["retained"] for r in rows),
        "prices",
        sum(r["tested"] for r in rows),
    )
    for label in ("last", "far", "one", "near19", "nearest", "fixed", "extent"):
        group = [r for r in rows if r["name"] == label]
        print(
            label,
            min(r["min_E"] for r in group),
            min(r["min_required_gap"] for r in group),
            len(group),
        )
    tests = read_rows(folder / "paid.tsv")
    require(
        len(tests) == 12
        and all(row["total"] == "629" and row["accepted"] == "1" for row in tests),
        "admissions",
    )
    for budget in ("forward", "reverse"):
        print(budget, sum(int(row["edges"]) for row in tests if row["run"] == budget))
    trace = (folder / "pair.log").read_text().splitlines()
    fields = ["first", "moves", "unique", "pairs", "priced", "profiles", "wins", "best"]
    paid = [
        dict(zip(fields, map(int, r.split()[1:]), strict=True))
        for r in trace
        if r.startswith("paid ")
    ]
    require(
        len(paid) == 3
        and sum(r["moves"] for r in paid) == 129499
        and max(r["wins"] for r in paid) == 0,
        "lookahead",
    )
    output = folder / "paired.tsv"
    table(output, paid, check=check or output.exists())
    print({k: sum(r[k] for r in paid) for k in fields[1:-1]})
    for cohort in ["near19", "last"]:
        counts = [
            list(map(int, p.read_text().split()))
            for p in (folder / "conditional" / cohort).glob("*.counts")
        ]
        require(len(counts) == 3, "conditional coverage")
        print(cohort, [sum(row[i] for row in counts) for i in [0, 2, 3, 4]])


if __name__ == "__main__":
    cli = ArgumentParser()
    cli.add_argument("archive", type=Path)
    cli.add_argument("--check", action="store_true")
    a = cli.parse_args()
    grade(a.archive.resolve(), a.check)
