"""Restrict grading to fixed menus and compare outcomes at paired founder level."""

import argparse
import time
from collections import defaultdict
from pathlib import Path

import numpy as np
from foundry_time_grade import grade
from frontier_actions import require, table
from survive_predict import read_rows


def budget(rows):
    for r in rows:
        for k in (
            "gain",
            "cap_gain",
            "price",
            "score",
            "work",
            "p_win",
            "p_reply",
            "p_paid",
            "p_paths",
            "protect",
        ):
            r[k] = float(r[k])
    return rows


def intervals(root, check):
    """Report unadjusted intervals on paired sums for overlapping policy families."""
    out = []
    for panel in ("fresh", "anchors"):
        data = defaultdict(dict)
        for tag in [panel, "factors-" + panel]:
            for r in read_rows(root / (tag + "-trials.tsv")):
                data[r["method"]][r["case"]] = r
        comparisons = [
            ("spectral", "direct"),
            ("spectral", "price"),
            ("spectral", "shuffle"),
            ("direct", "price"),
            ("sheaf", "direct"),
            ("dmd", "direct"),
            ("transfer", "direct"),
            ("scaled-direct", "direct"),
            ("scaled-spectral", "spectral"),
            ("scaled-spectral", "scaled-direct"),
            ("scaled-spectral", "one-step"),
            ("all/exact", "all/direct"),
            ("all/exact", "all/sketch"),
            ("all/exact", "raw/exact"),
            ("all/exact", "price"),
            ("all/residual-exact", "all/residual"),
            ("all/residual-exact", "all/shuffle-exact"),
        ]
        for a, b in comparisons:
            keys = sorted(data[a])
            require(
                keys == sorted(data[b]) and len(keys) == 64, "unequal paired support"
            )
            idx = np.random.default_rng(7719320).integers(
                0, len(keys), (5000, len(keys))
            )
            for key in ("gain", "cap_gain"):
                d = np.array(
                    [float(data[a][c][key]) - float(data[b][c][key]) for c in keys]
                )
                lo, hi = np.percentile(d[idx].sum(1), [2.5, 97.5])
                out.append(
                    {
                        "panel": panel,
                        "method": a,
                        "control": b,
                        "field": key,
                        "saved": int(d.sum()),
                        "wins": int(sum(d > 0)),
                        "ties": int(sum(d == 0)),
                        "losses": int(sum(d < 0)),
                        "lo": round(float(lo), 2),
                        "hi": round(float(hi), 2),
                    }
                )
    table(root / "contrasts.tsv", out, check)


def run(u, check, watch):
    root = u / "time"
    start = time.monotonic()
    while watch and not (root / "fresh-summary.tsv").is_file():
        require(time.monotonic() - start < 2100, "waiting for grade")
        time.sleep(2)
    responses = budget(read_rows(root / "responses.tsv"))
    factors = read_rows(root / "factor-predictions.tsv")
    predictions = read_rows(root / "predictions.tsv") + read_rows(root / "scaled.tsv")
    # Keep every alias of a physical pair selected by one of the four fixed rules.
    anchors = {"p000", "p001", "p002", "p003"}
    available = {(r["case"], r["key"]) for r in responses if r["parent"] in anchors}
    matched = [r for r in responses if (r["case"], r["key"]) in available]
    require(len({r["case"] for r in matched}) == 64, "incomplete fixed menu")
    grade(root, "factors-fresh", factors, responses, check)
    grade(root, "factors-anchors", factors, matched, check)
    grade(root, "anchors", predictions, matched, check)
    intervals(root, check)
    print("fixed physical choices", len(available))


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("u", type=Path)
    cli.add_argument("--check", action="store_true")
    cli.add_argument("--watch", action="store_true")
    args = cli.parse_args()
    run(args.u.resolve(), args.check, args.watch)
