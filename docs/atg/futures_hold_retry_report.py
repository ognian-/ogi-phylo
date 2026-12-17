"""Founder-paired summary of the held verification control experiment."""

from pathlib import Path

import numpy as np
from alternatives_rights import read_rows, verify_pins
from construct_panel_donors import seal
from frontier_actions import require
from futures_hold_retry import CAP, METHODS, POLICIES, cli
from stitches_rights import save

SEED = 7719465
NUMBERS = (
    "extra",
    "headers",
    "attempts",
    "accepted",
    "original",
    "revised",
    "gain",
    "strict",
    "gross",
    "total",
    "without",
    "reduced",
    "predecessor",
)


def interval(values, indices):
    samples = np.asarray(values, dtype=np.int64)[indices].sum(axis=1)
    return [round(float(z), 3) for z in np.percentile(samples, [2.5, 97.5])]


def summarize(group, mode, records, n):
    require(len(records) == n, "roster")
    names = sorted(records)
    index = np.random.default_rng(SEED).integers(n, size=(5000, n))
    for method in METHODS:
        data = [records[c][method] for c in names]
        lost = [
            records[c]["full"]["revised"] - records[c][method]["revised"] for c in names
        ]
        saved = [
            records[c]["full"]["extra"] - records[c][method]["extra"] for c in names
        ]
        require(
            all(a >= 0 and b >= 0 for a, b in zip(lost, saved, strict=True))
            and all(r["total"] <= CAP and r["revised"] >= r["original"] for r in data),
            "counterfactual",
        )
        low, high = interval(lost, index)
        lo, hi = interval(saved, index)
        yield {
            "group": group,
            "policy": mode,
            "method": method,
            "n": n,
            **{k: sum(r[k] for r in data) for k in NUMBERS},
            "failures": sum(r["attempts"] - r["accepted"] for r in data),
            "peak": max(r["total"] for r in data),
            "misses": sum(x > 0 for x in lost),
            "lost": sum(lost),
            "lost_lo": low,
            "lost_hi": high,
            "saved": sum(saved),
            "saved_lo": lo,
            "saved_hi": hi,
            "preserved": int(not any(lost) and sum(saved) > 0),
        }


def run(archive, check):
    root = archive / "hold/retry"
    verify_pins(root / "ready.json")
    data = {}
    for row in read_rows(root / "routes.tsv"):
        key = row["group"], row["policy"]
        case = data.setdefault(key, {}).setdefault(row["case"], {})
        require(row["method"] not in case, "duplicate")
        case[row["method"]] = {k: int(row[k]) for k in NUMBERS}
    summary = [
        r
        for g, n in [("base", 64), ("multi", 16)]
        for p in POLICIES
        for r in summarize(g, p, data[g, p], n)
    ]
    out = root / "summary.tsv"
    save(out, summary, check)
    effects = []
    for (g, p), records in sorted(data.items()):
        for c, arms in sorted(records.items()):
            if arms["full"]["gain"]:
                effects.append(
                    {
                        "group": g,
                        "case": c,
                        "policy": p,
                        **{a: arms[a]["revised"] for a in METHODS},
                        "extra_gate": arms["gate"]["extra"],
                        "extra_full": arms["full"]["extra"],
                        "loss": arms["full"]["revised"] - arms["gate"]["revised"],
                    }
                )
    paths = [Path(__file__).resolve(), root / "ready.json", out]
    if effects:
        winners = root / "changes.tsv"
        save(winners, effects, check)
        paths.append(winners)
    seal(root / "report.json", paths, check)


if __name__ == "__main__":
    args = cli().parse_args()
    run(args.archive.resolve(), args.check)
