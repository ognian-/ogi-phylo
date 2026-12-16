"""Founder-weighted forecast diagnostics on the acquired union only."""

import argparse
from collections import defaultdict
from itertools import combinations
from math import sqrt
from pathlib import Path
from statistics import mean

from frontier_actions import digest, read, require, table
from memory_panel_grade import checkpoint
from memory_temporal import CLOCKS, HORIZONS, METHODS
from survive_predict import read_rows


def score_groups(groups, key):
    """Report separate errors in absolute level and within-founder differences."""
    mse = []
    centered = []
    orders = []
    for group in groups:
        scale = 1e6 if key == "work" else 1
        e = [(float(a[key]) - int(b[key])) / scale for a, b in group]
        mse.append(mean(x * x for x in e))
        mu = mean(e)
        if len(e) > 1:
            centered.append(mean((x - mu) ** 2 for x in e))
        votes = []
        for (f1, a), (f2, b) in combinations(group, 2):
            diff = int(a[key]) - int(b[key])
            if diff:
                delta = diff * (float(f1[key]) - float(f2[key]))
                votes.append(1 if delta > 0 else 0 if delta < 0 else 0.5)
        if votes:
            orders.append(mean(votes))
    return {
        "rmse": sqrt(mean(mse)),
        "within": sqrt(mean(centered)) if centered else None,
        "varying": len(orders),
        "concordance": mean(orders) if orders else None,
    }


def grade(m, check):
    root = m / "temporal"
    for name in ("lock.json", "variant-lock.json"):
        for file, pin in read(root / name).items():
            require(digest(Path(file)) == pin, "changed input")
    decisions = {
        (s["case"], s["schedule"], s["method"]): s["parent"]
        for s in read_rows(root / "decisions.tsv")
    }
    all_cases = sorted({c for c, _, _ in decisions})
    expected = {(c, p) for (c, _, _), p in decisions.items() if p != "ordinary"}
    rows = {}
    pop = defaultdict(list)
    for r in read_rows(m / "panel/history.tsv"):
        c, k, s = r["case"], r["parent"], r["schedule"]
        if (c, k) not in expected and k != "ordinary":
            continue
        r["cap64"] = checkpoint(r, 64_000_000)[0]
        rows[c, k, s] = r
        if (c, k) in expected:
            pop[c, s].append(k)
    require(
        len(rows) == (len(expected) + 64) * 4 and len(expected) == 165,
        "ledger coverage",
    )
    cases = [c for c in all_cases if pop[c, "early1"]]
    require(len(cases) == 63, "nonempty founders")
    pred = {}
    for file in ("predictions.tsv", "variant-forecasts.tsv"):
        for r in read_rows(root / file):
            c, k, s, method = r["case"], r["parent"], r["schedule"], r["method"]
            pred[c, k, s, method] = r
    metrics = []
    totals = []
    details = []
    for s in CLOCKS:
        for method in sorted({i[3] for i in pred}):
            groups = [
                [(pred[c, k, s, method], rows[c, k, s]) for k in sorted(pop[c, s])]
                for c in cases
            ]
            for h in (*HORIZONS, "work"):
                metrics.append(
                    {
                        "schedule": s,
                        "method": method,
                        "horizon": h,
                        **score_groups(groups, h),
                    }
                )
            selected = []
            for c in all_cases:
                paid = pop[c, s]
                ranking = lambda k, c=c, s=s, method=method: (
                    float(pred[c, k, s, method]["search4"]),
                    k,
                )
                k = min(paid, key=ranking) if paid else "ordinary"
                if method in METHODS:
                    require(k == decisions[c, s, method], "re-ranked primary rule")
                f = rows[c, k, s]
                direct = decisions[c, s, "direct"]
                compare = rows[c, direct, s]
                price = rows[c, decisions[c, s, "price"], s]
                menu = [rows[c, p, s] for p in paid] or [f]
                one = {
                    "schedule": s,
                    "method": method,
                    "case": c,
                    "parent": k,
                    "changed": int(k != direct),
                    "lead": int(compare["search4"]) - int(f["search4"]),
                    "lead64": int(compare["cap64"]) - int(f["cap64"]),
                    "vs_price": int(price["search4"]) - int(f["search4"]),
                    "work": int(f["work"]),
                }
                for key in ("arrival", *HORIZONS, "cap64"):
                    one[key] = int(f[key])
                    one["regret_" + key] = one[key] - min(int(v[key]) for v in menu)
                selected.append(one)
                details.append(one)
            totals.append(
                {
                    "schedule": s,
                    "method": method,
                    **{k: sum(r[k] for r in selected) for k in list(selected[0])[4:]},
                    "wins": sum(r["lead"] > 0 for r in selected),
                    "losses": sum(r["lead"] < 0 for r in selected),
                }
            )
    for name, data in [
        ("losses", metrics),
        ("scores", totals),
        ("selections", details),
    ]:
        table(root / f"{name}.tsv", data, check)


def trace(m, check):
    root = m / "temporal"
    offers = read_rows(root / "offers.tsv")
    retention = read_rows(root / "retention.tsv")
    decisions = read_rows(root / "decisions.tsv")
    history = read_rows(m / "panel/jobs.tsv")
    raw = {(r["case"], r["parent"], r["schedule"], r["job"]): r for r in history}
    seen = defaultdict(list)
    for r in offers:
        key = r["case"], r["parent"], r["schedule"], r["job"]
        h = raw[key]
        require(h["kind"] == r["kind"] and r["offers"] == h["accepted"], "job record")
        seen[r["schedule"], r["kind"]].append(r)
    tags = ("reply", "conditioned", "first", "strict", "reply_only")
    props = []
    for (s, k), group in sorted(seen.items()):
        props.append(
            {
                "schedule": s,
                "kind": k,
                "jobs": len(group),
                **{
                    t: sum(int(r[t]) for r in group)
                    for t in ("offers", "exact", "added", *tags)
                },
            }
        )
    table(root / "producers.tsv", props, check)
    summary = []
    for s in CLOCKS:
        for method in ("all", *METHODS):
            choices = {
                (r["case"], r["parent"])
                for r in decisions
                if r["schedule"] == s and r["method"] == method
            }
            for stage in ("2", "4", "6", "8"):
                selected = [
                    r
                    for r in retention
                    if r["schedule"] == s
                    and r["jobs"] == stage
                    and (method == "all" or (r["case"], r["parent"]) in choices)
                ]
                require(len(selected) == (165 if method == "all" else 63), "retention")
                summary.append(
                    {
                        "schedule": s,
                        "method": method,
                        "jobs": stage,
                        "n": len(selected),
                        **{
                            prefix + t: sum(int(r[prefix + t]) for r in selected)
                            for prefix in ("all_", "seen_", "")
                            for t in tags
                        },
                    }
                )
    table(root / "responses.tsv", summary, check)


if __name__ == "__main__":
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("m", type=Path)
    p.add_argument("--check", action="store_true")
    p.add_argument("--trace", action="store_true")
    a = p.parse_args()
    (trace if a.trace else grade)(a.m.resolve(), a.check)
