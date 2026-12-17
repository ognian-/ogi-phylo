"""Aggregate exact nomination and probe counts from an archived grid."""

import argparse
import csv
from pathlib import Path


def load(path):
    with path.open() as f:
        return list(csv.DictReader(f, delimiter="\t"))


def totals(rows, fields):
    return [sum(int(r[field]) for r in rows) for field in fields]


def run(root):
    base = root / "signal"
    g = load(base / "grid.tsv")
    p = load(base / "parents.tsv")
    distinct = "distinct-near"
    print(
        "case literal start prefix eligible-each near assigned cut dist-near dist-assign best rank position size-refine size-best"
    )
    for i in range(1, 11):
        case = f"d{i}"
        orders = [r for r in g if r["case"] == case and r["slack"] == "4"]
        basefan = [r for r in orders if r["fan"] == "0" and r["method"] == "direct2"]
        q = next(r for r in basefan if r["rule"] == distinct)
        s = next(
            r
            for r in orders
            if r["rule"] == distinct and r["fan"] == "1" and r["method"] == "direct2"
        )
        print(
            case,
            q["literal"],
            q["start"],
            basefan[0]["best"],
            *[r["eligible"] for r in basefan],
            q["best"],
            q["rank"],
            q["position"],
            s["start"],
            s["best"],
        )
    for fan, slack in (("0", "4"), ("0", "2"), ("1", "4")):
        print("fan", fan, "slack", slack)
        subset = [r for r in g if r["fan"] == fan and r["slack"] == slack]
        rules = list(dict.fromkeys(r["rule"] for r in subset))
        methods = list(dict.fromkeys(r["method"] for r in subset))
        for rule in rules:
            for method in methods:
                if rule != distinct and method not in ("direct2", "fixed4", "all"):
                    continue
                choices = [
                    r for r in subset if r["rule"] == rule and r["method"] == method
                ]
                print(
                    rule,
                    method,
                    *totals(
                        choices,
                        [
                            "scanned",
                            "unique",
                            "eligible",
                            "best",
                            "moves",
                            "novel",
                            "reversals",
                        ],
                    ),
                    *[r["best"] for r in choices if r["case"] in ("d2", "d10")],
                )
    print(
        "nearest",
        [
            (r["case"], r["nearest"])
            for r in p
            if r["rule"] == distinct and r["fan"] == "0"
        ],
    )
    print("matched payments")
    paid = load(base / "paid.tsv")
    for arm in ["prefix", "direct", "size"]:
        trials = [r for r in paid if r["arm"] == arm]
        trials.extend(
            r
            for r in paid
            if r["arm"] == "prefix" and r["case"] not in [q["case"] for q in trials]
        )
        print(
            arm,
            *totals(
                trials,
                ["offer", "job2", "job4", "job6", "job8", "work", "producer", "verify"],
            ),
        )
    for label in ["direct", "size", "prefix", "near", "late"]:
        rows = load(base / ("late.tsv" if label == "late" else "spr/" + label + ".tsv"))
        strict = [r for r in rows if int(r["strict"])]
        print(
            label,
            len(rows),
            *totals(
                rows,
                ["queries", "selected", "strict", "recovered", "ties", "different"],
            ),
            [(r["start"], r["best"], r["direct"]) for r in strict],
        )


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("archive", type=Path)
    run(cli.parse_args().archive.resolve())
