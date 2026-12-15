"""Summarize paired shared-grammar runs from expand_joint.py."""

import argparse
import csv
import json
from pathlib import Path

from expand_joint import ARMS, digest


def compare(rows, ref, arm, key):
    delta = [int(g[ref][key]) - int(g[arm][key]) for g in rows]
    return (
        sum(x > 0 for x in delta),
        delta.count(0),
        sum(x < 0 for x in delta),
        sum(delta),
    )


def check_receipt(folder, row):
    dest = folder / row["case"] / row["arm"]
    receipt = json.loads((dest / "replay.json").read_bytes())
    witness = receipt["best_checked"]
    fields = {
        "lower": receipt["lower_bound"],
        "upper": receipt["upper_bound"],
        "gap": receipt["gap"],
        "proofs": receipt["proofs"],
        "total": witness["TOTAL"],
        "ua": witness["actual_UA"],
        "literal": witness["literal_sha256"],
    }
    if any(row[key] != str(value) for key, value in fields.items()):
        raise ValueError(f"receipt changed, {dest}")


def report(folder):
    expected = {"asym": 72, "prior": 96, "stress": 120}
    with (folder / "calls.tsv").open() as f:
        calls = list(csv.DictReader(f, delimiter="\t"))
    groups = {}
    for r in calls:
        key, arm = r["case"], r["arm"]
        controls = groups.setdefault(key, {})
        if arm not in ARMS or arm in controls or not r["lower"] or not r["upper"]:
            raise ValueError(r)
        check_receipt(folder, r)
        controls[arm] = r
    if set(groups) != {
        f"{kind}-{i:03}" for kind, n in expected.items() for i in range(n)
    }:
        raise ValueError("case list changed")
    plan = json.loads((folder / "PLAN.json").read_bytes())
    if tuple(plan["arms"]) != ARMS:
        raise ValueError("arm list changed")
    for path, key in plan["pins"].items():
        pin = Path(path)
        # The first experiment archived its driver before --seed was added.
        if pin.name == "expand_joint.py" and (folder / pin.name).is_file():
            pin = folder / pin.name
        if digest(pin) != key:
            raise ValueError(f"pin changed, {path}")
    for kind, count in expected.items():
        cases = [
            rows
            for key, rows in groups.items()
            if key.startswith(kind + "-") and len(rows) == len(ARMS)
        ]
        if len(cases) != count:
            raise ValueError(f"incomplete {kind} panel")
        for arm in ARMS:
            samples = [by_case[arm] for by_case in cases]
            row = {
                "group": kind,
                "arm": arm,
                "n": len(cases),
                "root_calls": sum(int(r["work"]) > 0 for r in samples),
                "expanded": sum(r["expansion"] == "complete" for r in samples),
                "root_wins": sum(bool(r["winner"]) for r in samples),
                "root_gain": sum(
                    int(r["before"]) - int(r["root"]) for r in samples if r["winner"]
                ),
                "root_commits": sum(int(r["accepted"]) for r in samples),
                "root_work": sum(int(r["work"]) for r in samples),
                "searches": sum(int(r["searches"]) for r in samples),
                "proofs": sum(int(r["proofs"]) for r in samples),
                "optima": sum(int(r["gap"]) == 0 for r in samples),
                "gain_keep_base": sum(
                    max(0, int(g["base"]["total"]) - int(g[arm]["total"]))
                    for g in cases
                ),
            }
            for key in ("total", "lower", "upper", "gap"):
                row[key] = sum(int(r[key]) for r in samples)
            for ref in ("ordinary", "base", "direct", "contraction", "spectral"):
                for key in ("total", "lower", "upper", "gap"):
                    values = compare(cases, ref, arm, key)
                    if key == "lower":
                        values = values[2], values[1], values[0], -values[3]
                    for stat, x in zip(
                        ("wins", "ties", "losses", "gain"), values, strict=True
                    ):
                        row[f"{ref}_{key}_{stat}"] = x
            yield row


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("folder", type=Path)
    args = parser.parse_args()
    rows = list(report(args.folder))
    with (args.folder / "summary.tsv").open("x") as f:
        writer = csv.DictWriter(f, fieldnames=rows[0], delimiter="\t")
        writer.writeheader()
        writer.writerows(rows)


if __name__ == "__main__":
    main()
