"""Exploratory crossing of the sealed acquisition and survivor policies."""

import argparse
from pathlib import Path

from frontier_actions import require, table
from preserve_race_grade import inputs
from preserve_race_model import (
    ARMS,
    CAPS,
    CASES,
    MODELS,
    calendar,
    priority,
    settlement,
)
from preserve_race_validate import interval
from survive_predict import read_rows


def cross(t):
    feats, h = inputs(t)
    root = t / "race"
    plans = {
        (x["case"], x["method"], int(x["cap"])): x
        for x in read_rows(root / "regret.tsv")
    }
    alternatives = {
        (r["case"], int(r["cap"]), r["method"], int(r["depth"]), r["arm"]): r
        for r in read_rows(root / "forecasts.tsv")
        if r["action"] == "retain"
    }
    result = []
    tests = []
    for cap in CAPS:
        scores = {}
        for opener in ("1", "2", "3", "4", *MODELS):
            for survivor in ("solo", "price", *MODELS):
                batch = []
                two = 0
                for c in CASES:
                    k = (
                        int(opener)
                        if opener.isdigit()
                        else int(plans[c, opener, cap]["depth"])
                    )
                    prefix = ARMS[:k]
                    start = feats[c, ARMS[0]]
                    first, *others = priority({a: feats[c, a] for a in prefix})
                    parent = ""
                    if survivor == "price" and others:
                        parent = others[0]
                    elif survivor in MODELS:
                        best = 0
                        for candidate in others:
                            row = alternatives.get((c, cap, survivor, k, candidate))
                            if row and int(row["buy"]) and float(row["gain"]) > best:
                                best = float(row["gain"])
                                parent = candidate
                    agenda = [("step0", a) for a in prefix] + calendar(first, parent)
                    actual = settlement(
                        h, c, cap * 10**6 - start["bootstrap"], start["start"], agenda
                    )
                    if survivor == opener or (opener == "4" and survivor == "price"):
                        require(
                            actual == int(plans[c, survivor, cap]["score"]),
                            "policy drift",
                        )
                    batch.append(actual)
                    two += bool(parent)
                scores[opener, survivor] = batch
                result.append(
                    {
                        "cap": cap,
                        "opening": opener,
                        "retention": survivor,
                        "score": sum(batch),
                        "two": two,
                    }
                )
        for axis in ("opening", "retention"):
            for keep in MODELS if axis == "opening" else ("1", "2", "3", "4", *MODELS):
                for base in ("linear", "shuffle"):
                    a, b = (
                        (scores[base, keep], scores["residual", keep])
                        if axis == "opening"
                        else (scores[keep, base], scores[keep, "residual"])
                    )
                    tests.append(
                        {
                            "cap": cap,
                            "axis": axis,
                            "held": keep,
                            "base": base,
                            **interval([x - y for x, y in zip(a, b, strict=True)]),
                        }
                    )
    return result, tests


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("t", type=Path)
    cli.add_argument("--check", action="store_true")
    args = cli.parse_args()
    t = args.t.resolve()
    rows, tests = cross(t)
    table(t / "race/crossed.tsv", rows, args.check)
    table(t / "race/crossed_intervals.tsv", tests, args.check)
