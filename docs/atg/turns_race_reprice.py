"""Exploratory repricing on genuinely paid and natively metered interventions."""

import argparse
from pathlib import Path

from frontier_actions import require, table
from turns_race_grade import CASES, bootstrap, histories
from turns_race_inspect import panel
from turns_race_model import RANKERS

MINIMUM = 12_000_000


def select(route, metric, q, previous, owner):
    """Override the forecast check only with a proof and room for both minimum dispatches."""
    if route == "locked" or not owner or q[0]["room"] < 2 * MINIMUM:
        return previous
    if route == "fallback" and any(v["eligible"] for v in q):
        return previous
    if route == "minimum" and max(v["linear"] for v in q) <= 0:
        return ""

    def rank(row):
        if metric == "price-rank":
            return (-row["gap"],)
        if metric == "strict":
            return (row["strict"],)
        if metric == "linear":
            return (row["linear"],)
        return row["strict"], row[metric.split("-")[1]]

    return max(q, key=rank)["parent"]


def run(w):
    plans, pairs = panel(w)
    results, paid = histories(w, plans)
    records, totals = [], []
    for metric in RANKERS:
        for route in ("locked", "minimum", "always", "fallback"):
            selected = []
            for c in CASES:
                old = plans[c, metric]["parent"]
                target = metric
                chosen = old
                change = 0
                if c in pairs:
                    owner = any(
                        int(r["lower"])
                        for r in paid[c, "leader"]
                        if r["step"] in ("initial", "step0")
                    )
                    chosen = select(route, metric, pairs[c], old, owner)
                    target = ("candidate-" + chosen) if chosen else "leader"
                    change = int(chosen != old)
                result = results[c, target]
                observed = results[c, metric]
                require(
                    int(result["used"]) <= 256000000 and int(result["lower"]) > 0,
                    "budget or proof",
                )
                out = {
                    "case": c,
                    "metric": metric,
                    "mode": route,
                    "method": target,
                    "changed": change,
                    "kept": int(bool(chosen) and c in pairs),
                    **{
                        k: int(result[k])
                        for k in (
                            "score",
                            "lower",
                            "used",
                            "jobs",
                            "verify_work",
                            "producer_work",
                        )
                    },
                    "saving": int(observed["score"]) - int(result["score"]),
                    "delta": int(result["lower"]) - int(observed["lower"]),
                    "work_delta": int(result["used"]) - int(observed["used"]),
                    "witness": result["witness"],
                    "proof": result["proof"],
                }
                records.append(out)
                selected.append(out)
            totals.append(
                {
                    "metric": metric,
                    "mode": route,
                    **{
                        k: sum(r[k] for r in selected)
                        for k in (
                            "changed",
                            "kept",
                            "score",
                            "lower",
                            "used",
                            "jobs",
                            "verify_work",
                            "producer_work",
                            "delta",
                            "work_delta",
                        )
                    },
                    "max": max(r["used"] for r in selected),
                    **bootstrap([r["saving"] for r in selected]),
                }
            )
    return {"reprice": records, "reprice-totals": totals}


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("w", type=Path)
    cli.add_argument("--check", action="store_true")
    args = cli.parse_args()
    for name, batch in run(args.w.resolve()).items():
        path = args.w / "race" / f"{name}.tsv"
        table(path, batch, check=args.check or path.exists())
        print(name, len(batch))
