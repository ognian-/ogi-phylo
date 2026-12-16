"""Exploratory robustness of a terminal cover under two donor laws.

Only the two earlier scenario tables enter the proposed sets. This comparison
was added after the shifted outcomes were known, with no budget claim.
"""

import argparse
from itertools import combinations
from pathlib import Path

import numpy as np

from frontier_actions import digest, read, require, table
from frontier_trials import data
from response_intervene_bits import predict
from response_schedule_envelope import cover
from response_schedule_lock import ALL, EXTRA, SEED, read_rows


def exact(values, costs):
    labels = list(range(len(costs)))
    chosen = cover(labels, values, costs)
    # Independent exhaustive enumeration for a small feasible upper bound.
    limit = sum(costs[k] for k in chosen)
    goal = values.min(1)
    for n in range(1, len(labels) + 1):
        if sum(sorted(costs)[:n]) > limit:
            break
        for subset in combinations(labels, n):
            total = sum(costs[k] for k in subset)
            if (total, subset) < (limit, chosen):
                require(np.any(values[:, subset].min(1) > goal), "cheaper exact cover")
    return chosen


def evaluate(q, check):
    root = q / "schedule"
    source = q / "intervene"
    require(
        digest(source / "preview.npz")
        == read(source / "freeze.json")["files"]["preview.npz"],
        "wrong preview",
    )
    shifted = read(q / "audit/forecast.json")
    for path in (
        root / "forecast.json",
        q / "fresh/physical/test.jsonl",
        Path(__file__).with_name("response_audit_lock.py"),
    ):
        require(digest(path) == shifted["inputs"][path.name], "wrong shifted law")
    triples = shifted["triple"]
    prices = read(root / "freeze.json")["cost_totals"]
    tables = {}
    with np.load(source / "preview.npz") as f:
        codes = f["codes"]
        scores = f["scores"]
    for i, case in enumerate(EXTRA):
        x = data(f"literal-{SEED}/{case}")
        larger = np.array([triples[case][a] for a in ALL]).T
        matrix = np.vstack([codes[i], larger])
        forecast = predict(x, matrix)
        require(np.array_equal(scores[i], forecast[:50]), "preview reconstruction")
        for rule, rows in [
            ("two", forecast[:50]),
            ("three", forecast[50:]),
            ("both", forecast),
        ]:
            selected = exact(rows[:, :, -1], [prices[a] for a in ALL])
            tables[case, rule] = (len(rows), [ALL[k] for k in selected])
    out = []
    for panel in ("oracle", "triple"):
        files = read_rows(root / panel / "actions/held.tsv")
        held = {(r["case"], r["candidate_id"]): int(r["score"]) for r in files}
        for (case, rule), (size, selected) in tables.items():
            best = min(held[case, a] for a in ALL)
            actual = min(held[case, a] for a in selected)
            out.append(
                {
                    "panel": panel,
                    "case": case,
                    "rule": rule,
                    "scenarios": size,
                    "n": len(selected),
                    "names": ",".join(selected),
                    "score": actual,
                    "loss": actual - best,
                }
            )
    table(root / "union.tsv", out, check=check)


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("archive", type=Path)
    cli.add_argument("--check", action="store_true")
    args = cli.parse_args()
    evaluate(args.archive.resolve(), args.check)
