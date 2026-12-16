"""Founder-paired endpoint and cost summaries for the active neutral experiment."""

import argparse
from pathlib import Path

import numpy as np

from construct_panel_donors import seal
from frontier_actions import digest, require, table
from resume_panel import SEED, STUDY
from survive_predict import read_rows


def budget(row, cap):
    """Last affordable published prefix. Restore a paid incumbent at zero suffix cost."""
    score = int(row["before"])
    if int(row["first_work"]) <= cap:
        score = int(row["first_score"])
    for j in range(int(row["rounds"]) + 1):
        if int(row[f"work{j}"]) > cap:
            break
        score = int(row[f"search{j}"])
    return score


def bootstrap(delta):
    samples = np.random.default_rng(SEED).choice(delta, size=(5000, len(delta)))
    return np.percentile(samples.sum(axis=1), (2.5, 97.5))


def compare(left, right, group):
    a, b = left[0]["method"], right[0]["method"]
    pairs = list(zip(left, right, strict=True))
    require(
        all(
            x["case"] == y["case"]
            and x["before"] == y["before"]
            and x["common_work"] == y["common_work"]
            and x["prior_lower"] == y["prior_lower"]
            for x, y in pairs
        ),
        "mismatched pairing",
    )

    def difference(field):
        return np.array([int(x[field]) - int(y[field]) for x, y in pairs])

    first, delta = difference("arrival"), difference("score")
    lo, hi = bootstrap(delta)
    return {
        "baseline": a,
        "contender": b,
        "group": group,
        "n": len(pairs),
        "quote_saving": difference("quoted").sum(),
        "arrival_saving": first.sum(),
        **{f"stage{i}_saving": difference(f"search{i}").sum() for i in range(1, 5)},
        "saving": delta.sum(),
        "lo": lo,
        "hi": hi,
        "wins": (delta > 0).sum(),
        "ties": (delta == 0).sum(),
        "losses": (delta < 0).sum(),
        "ahead": (first > 0).sum(),
        "behind": (first < 0).sum(),
        "ahead_lose": ((first > 0) & (delta < 0)).sum(),
        "ahead_tie": ((first > 0) & (delta == 0)).sum(),
        "behind_win": ((first < 0) & (delta > 0)).sum(),
        "same_admission": sum(
            x["admission_sha"] == y["admission_sha"] for x, y in pairs
        ),
        "same_producer_sequence": sum(
            x["producers"] == y["producers"] for x, y in pairs
        ),
        "same_final": sum(x["witness_sha"] == y["witness_sha"] for x, y in pairs),
        "common_floor": sum(
            bool(x["retained_lower"] and y["retained_lower"]) for x, y in pairs
        ),
        "floor_change": sum(
            int(y["retained_lower"]) - int(x["retained_lower"])
            for x, y in pairs
            if x["retained_lower"] and y["retained_lower"]
        ),
        "work_saving": difference("work").sum(),
    }


def totals(rows):
    costs = (
        "common_work",
        "work",
        "construct_work",
        "producer_work",
        "chart_work",
        "profile_work",
        "proof_work",
        "verify_work",
    )

    def count(k):
        return sum(int(x[k]) for x in rows)

    def gain(k):
        return count("before") - count(k)

    return {
        "method": rows[0]["method"],
        "n": len(rows),
        "offered": count("offered"),
        "accepted": count("accepted"),
        "changed_neutral": count("changed_neutral"),
        "first_edges": count("first_edges"),
        "scans": count("scans"),
        "shifted": count("shifted"),
        "before": count("before"),
        "quote": gain("quoted"),
        "arrival": gain("arrival"),
        **{f"stage{i}": gain(f"search{i}") for i in range(1, 5)},
        "total": count("score"),
        "jobs": count("jobs"),
        "proofs": count("proofs"),
        "fresh_floor_count": sum(bool(x["best_lower"]) for x in rows),
        "prior_floor_count": sum(bool(x["prior_lower"]) for x in rows),
        "retained_sum": sum(
            int(x["retained_lower"]) for x in rows if x["retained_lower"]
        ),
        "retained_count": sum(bool(x["retained_lower"]) for x in rows),
        "floor_increase": sum(
            int(x["retained_lower"]) - int(x["prior_lower"])
            for x in rows
            if x["prior_lower"]
        ),
        **{k: count(k) for k in costs},
        **{
            k: round(sum(float(x[k]) for x in rows), 6)
            for k in ("solve_cpu", "check_cpu")
        },
        "rss_kib": max(int(x["rss_kib"]) for x in rows),
        **{
            f"saved_{cap}M": count("before")
            - sum(budget(x, cap * 1_000_000) for x in rows)
            for cap in (16, 32, 64, 256)
        },
    }


def main(q, check):
    root = q / "active"
    files = [root / "history.tsv", root / "direct/history.tsv"]
    arms = [*STUDY["arms"], "propagate"]
    rows = [r for f in files for r in read_rows(f)]
    panel = {
        a: sorted((r for r in rows if r["method"] == a), key=lambda r: r["case"])
        for a in arms
    }
    require(
        len(rows) == 512
        and all(len(r) == len({x["case"] for x in r}) == 64 for r in panel.values()),
        "panel length",
    )
    require(
        all(int(r["jobs"]) == 8 and int(r["rounds"]) == 4 for r in rows),
        "short schedule",
    )
    require(
        all(
            len(
                {
                    panel[arm][i]["first_sha"]
                    for arm in ("neutral", "active", "active-wide", "active-band")
                }
            )
            == 1
            for i in range(64)
        ),
        "different neutral grammar",
    )
    comparisons = [
        compare(panel[a], panel[b], "all") for a in arms for b in arms if a != b
    ]
    eligible = {x["case"] for x in panel["propagate"] if int(x["eligible"])}

    def supported(a):
        return [r for r in panel[a] if r["case"] in eligible]

    comparisons.extend(
        compare(supported("propagate"), supported(b), "binary")
        for b in ("active", "active-wide", "active-band")
    )
    by_arm = [totals(rs) for rs in panel.values()]
    for path, data in (
        (root / "totals.tsv", by_arm),
        (root / "comparisons.tsv", comparisons),
    ):
        table(path, data, check=check or path.exists())
        files.append(path)
        print(path, digest(path))
    seal(
        root / "grade.json",
        [Path(__file__), root / "audit.json", root / "direct/launch.json", *files],
        check,
    )


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("archive", type=Path)
    cli.add_argument("--check", action="store_true")
    args = cli.parse_args()
    main(args.archive.resolve(), args.check)
