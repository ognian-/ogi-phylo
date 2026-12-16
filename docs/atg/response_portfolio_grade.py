"""Audit the resource ledger and compare paired final portfolio scores."""

import argparse
import csv
from pathlib import Path

import numpy as np
from frontier_actions import read, require, table
from response_portfolio import CAP, CASES, tariff


def data(path):
    with path.open() as stream:
        return list(csv.DictReader(stream, delimiter="\t"))


def audit(base):
    locked = read(base / "choices.json")
    branches = data(base / "branches.tsv")
    b = {r["key"]: r for r in branches}
    require(
        len(b) == len(branches)
        and b.keys() == read(base / "dispatch.json")["requests"].keys(),
        "branch set",
    )
    bills = data(base / "results.tsv")
    index = {(r["case"], r["policy"]): r for r in bills}
    require(len(index) == len(bills) == 7 * len(CASES), "policy set")
    for f in locked:
        case = f["case"]
        for p, actions in f["policy"].items():
            r = index[case, p]
            executed = [b[case + "/" + name] for name in actions]
            native = sum(int(z["work"]) for z in executed)
            replay = sum(tariff(round(float(z["check_cpu"]) * 1e9)) for z in executed)
            bill = native + replay + tariff(f["cpu_ns"][p])
            require(
                r["choices"].split(",") == actions
                and int(r["score"]) == min(int(z["literal"]) for z in executed)
                and int(r["count"]) == len(actions)
                and int(r["native"]) == native
                and int(r["replay"]) == replay
                and int(r["forecast"]) == tariff(f["cpu_ns"][p])
                and int(r["bill"]) == bill <= CAP,
                "mismatched policy charge",
            )
    return index


def repeat(base):
    """Timing is allowed to change. Check the original request and witness pins."""
    first = base / "overrun"
    if not first.exists():
        return
    dispatch = read(base / "dispatch.json")
    old = read(first / "dispatch.json")
    for k in ("requests", "freeze"):
        require(dispatch[k] == old[k], "selection changed after overrun")
    for key in dispatch["requests"]:
        before, after = [read(d / "runs" / key / "check.stdout") for d in (first, base)]
        for field in ("best_checked", "lower_bound", "upper_bound"):
            require(before[field] == after[field], ("changed replay", field, key))
    print("Reproduced original witness and endpoint checks", len(dispatch["requests"]))


def evaluate(base, check=False):
    index = audit(base)
    repeat(base)
    policies = (
        "greedy",
        "direct",
        "response",
        "single",
        "marginal",
        "independent",
        "joint",
    )
    scores = {p: np.array([int(index[c, p]["score"]) for c in CASES]) for p in policies}
    resample = np.random.default_rng(13912).integers(
        len(CASES), size=(5000, len(CASES))
    )
    totals = []
    for p in policies:
        delta = scores[p] - scores["joint"]
        low, high = np.quantile(delta[resample].sum(1), [0.025, 0.975])
        charges = {
            k: sum(int(index[c, p][k]) for c in CASES)
            for k in ("count", "score", "native", "replay", "forecast", "bill")
        }
        changed = sum(
            set(index[c, p]["choices"].split(","))
            != set(index[c, "joint"]["choices"].split(","))
            for c in CASES
        )
        totals.append(
            {
                "policy": p,
                **charges,
                "joint_gain": delta.sum(),
                "lo": low,
                "hi": high,
                "different_sets": changed,
                "wins": sum(delta > 0),
                "losses": sum(delta < 0),
            }
        )
    table(base / "paired.tsv", totals, check)
    print((base / "paired.tsv").read_text())


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("archive", type=Path)
    cli.add_argument("--check", action="store_true")
    args = cli.parse_args()
    evaluate(args.archive / "portfolio", args.check)
