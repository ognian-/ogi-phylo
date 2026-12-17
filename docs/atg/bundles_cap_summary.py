"""Summarize optimizer stages, retaining setup, fallback and replay costs separately."""

import argparse
import csv
import json
from pathlib import Path

from bundles_cap import CHECK, TOL, next_target
from bundles_cap_pool import CASES
from foundry_face import require


def row(root, c):
    folder = root / c
    r = json.loads((folder / "pricing.json").read_text())
    s = json.loads((folder / "singles.json").read_text())
    steps = json.loads((folder / "closure.json").read_text())
    require(
        s["pin"] == r["sha"]
        and r["case"] == c
        and s["base"] == r["initial"]["objective"],
        "changed roster",
    )
    probes = r["probes"]
    h, old = probes[:2]
    selected = probes[-1]
    require(set(s["pool"]) == {j for p in probes for j in p["new"]}, "singleton menu")
    require(
        [i for i, v in zip(s["pool"], s["values"], strict=True) if v > s["base"] + TOL]
        == s["direct"],
        "singleton check",
    )
    require(sorted(s["direct"] + s["residual"]) == s["pool"], "singleton partition")
    require(next_target(s["base"]) == r["target"], "wrong threshold")
    for p in probes:
        if p["cap"] is not None and p["forecast"] is not None:
            require(
                abs(p["forecast"] - p["cap"] - p["margin"] / p["lag"]) < CHECK
                and p["after"] + CHECK >= p["forecast"],
                "forecast",
            )
        require(p["after"] <= h["after"] + CHECK, "hard control")
    used = set()
    value = s["base"]
    for step in steps:
        require(
            abs(value - step["before"]) <= CHECK
            and not used.intersection(step["picks"]),
            "stale activation",
        )
        used.update(step["picks"])
        require(used <= set(s["pool"]), "foreign row")
        value = step["after"]
    metrics = {
        "case": c,
        "start": s["base"],
        "target": r["target"],
        "probes": len(probes) - 2 or 1,
        "setup_cpu": r["setup"],
        "initial_cpu": r["initial"]["cpu"],
        "old_n": len(old["new"]),
        "old_fit": old["after"],
        "old_cpu": old["cpu"] + old["refit"],
        "target_n": len(selected["new"]),
        "predicted": selected["forecast"],
        "target_fit": selected["after"],
        "target_cpu": sum(p["cpu"] + p["refit"] for p in probes[2:] or [old]),
        "screen_cpu": selected["cpu"],
        "hard_n": len(h["new"]),
        "hard_fit": h["after"],
        "hard_cpu": h["cpu"] + h["refit"],
        "oracle_menu": len(s["pool"]),
        "single_plus": len(s["direct"]),
        "alone": max(s["values"]),
        "direct": s["direct_fit"]["objective"],
        "residual": s["residual_fit"]["objective"],
        "interaction": s["synergy"],
        "classify_and_fit_cpu": s["cpu"],
        "sweeps": len(steps),
        "interaction_sweeps": sum(step["mode"] == "interaction" for step in steps),
        "final": value,
        "closure_cpu": steps[-1]["elapsed_cpu"],
    }
    return metrics


def run(root, check):
    rows = [row(root, c) for c in CASES]
    path = root / "summary.tsv"
    if not check:
        with path.open("w") as stream:
            writer = csv.DictWriter(
                stream, fieldnames=rows[0], delimiter="\t", lineterminator="\n"
            )
            writer.writeheader()
            writer.writerows(rows)
    with path.open() as stream:
        require(
            list(csv.DictReader(stream, delimiter="\t"))
            == [{k: str(v) for k, v in x.items()} for x in rows],
            "summary",
        )
    for line in rows:
        print(
            " ".join(
                str(round(x, 5)) if isinstance(x, float) else str(x)
                for x in line.values()
            )
        )


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("out", type=Path)
    cli.add_argument("--check", action="store_true")
    a = cli.parse_args()
    run(a.out, a.check)
