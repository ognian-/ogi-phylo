"""Exploratory reachability controls on four existing matched-arm cohorts."""

import argparse
import json
from collections import defaultdict
from pathlib import Path

import numpy as np
from alternatives_race_grade import trace
from cursors_race_grade import interval
from cursors_race_model import ARMS, CASES, SEED, forecast, load, previous
from frontier_actions import require, table
from preserve_race_model import histories, priority
from survive_predict import read_rows


def controls(r):
    return {
        "price": -r["score"],
        "strict": r["strict"],
        "largest": r["max_gain"],
        "one_move": r["max_gain"] - r["score"],
        "sum": r["sum_gain"],
        "all_moves": r["sum_gain"] - r["score"],
        "job2": r["j2"],
    }


def measure(w):
    models, bank = load(w)
    expected = {
        (q["case"], q["method"]): q["parent"]
        for q in read_rows(w / "race/decisions.tsv")
        if q["cap"] == "256"
    }
    for seed, source in (
        (7719321, w.parent / "atg-bundles.I7Sm4FPE"),
        (7719322, w.parent / "atg-preserve.NpNf9xFy"),
        (7719323, previous(w)),
        (SEED, w),
    ):
        f = source / ("clock" if seed == 7719321 else "race") / "features.tsv"
        rows = {
            (r["case"], r["arm"]): {
                k: json.loads(v) for k, v in r.items() if k not in ("case", "arm")
            }
            for r in read_rows(f)
        }
        history = histories(source)
        for c in CASES:
            paid = {a: {"coordinate": 0, **rows[c, a]} for a in ARMS}
            a, *other = priority(paid)
            bootstrap = paid[a]["bootstrap"]
            for t in ARMS:
                require(
                    history[c, t, "step0"][-1] == (paid[t]["work"], paid[t]["score"]),
                    "different prefixes",
                )
            _, quotes, _ = forecast(models, bank, c, paid, bootstrap)
            pair = [r for r in quotes if int(r["cap"]) == 256]
            require([r["parent"] for r in pair] == other, "reordered")
            room = pair[0]["room"]
            if room < 0:
                continue
            margins = [
                trace(history, c, room, paid[a]["score"], a, b)["actual"] for b in other
            ]
            eligible = [j for j, q in enumerate(pair) if q["eligible"]]
            buy = bool(eligible) and max(pair[i]["linear"] for i in eligible) > 0
            rank = [
                {
                    **controls(paid[b]),
                    **{
                        k: pair[j][k]
                        for k in ("linear", "incidence", "shrunk", "full", "shuffle")
                    },
                }
                for j, b in enumerate(other)
            ]
            for method in rank[0]:
                diff = rank[0][method] - rank[1][method]
                target = margins[0] - margins[1]
                j = (
                    max(
                        eligible,
                        key=lambda j, method=method, rank=rank: rank[j][method],
                    )
                    if buy
                    else None
                )
                vote = other[j] if buy else ""
                if seed == SEED and method not in (
                    "strict",
                    "largest",
                    "one_move",
                    "sum",
                    "all_moves",
                    "job2",
                ):
                    require(
                        vote
                        == expected[c, method if method != "price" else "price-rank"],
                        "different rank",
                    )
                yield {
                    "seed": seed,
                    "case": c,
                    "method": method,
                    "ordered": int(bool(target)),
                    "gap": diff,
                    "truth": target,
                    "hit": (0.5 + 0.5 * np.sign(diff * target)) if target else "",
                    "retained": int(buy),
                    "vote": vote,
                    "saving": margins[j] if buy else 0,
                    "tie": int(target != 0 and diff == 0),
                    "oracle": max(margins[i] for i in eligible) if buy else 0,
                }


def groups(rows):
    by = defaultdict(list)
    for r in rows:
        by[r["seed"], r["method"]].append(r)
    for (seed, m), batch in by.items():
        informative = [r["hit"] for r in batch if r["ordered"]]
        baseline = {r["case"]: r["saving"] for r in by[seed, "linear"]}
        gains = {r["case"]: r["saving"] - baseline[r["case"]] for r in batch}
        yield {
            "seed": seed,
            "method": m,
            "markets": len(batch),
            "distinct": len(informative),
            "accuracy": float(np.mean(informative)),
            "correct": float(sum(informative)),
            "ties": sum(r["tie"] for r in batch),
            "retained": sum(r["retained"] for r in batch),
            "regret": sum(r["oracle"] - r["saving"] for r in batch),
            "net": sum(r["saving"] for r in batch),
            **interval([gains.get(c, 0) for c in CASES]),
        }


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("w", type=Path)
    cli.add_argument("--check", action="store_true")
    args = cli.parse_args()
    rows = list(measure(args.w.resolve()))
    for label, batch in (("local_events", rows), ("local", list(groups(rows)))):
        path = args.w / "race" / f"{label}.tsv"
        table(path, batch, check=args.check or path.exists())
        print(label, len(batch))
