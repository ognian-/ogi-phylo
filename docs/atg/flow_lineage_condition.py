"""Probe whether the current selected witness predicts future score agreement.

All 66 unordered sibling comparisons per founder. No forecast intervention.
Read only the tables already emitted by flow_lineage.py.
"""

import argparse
from collections import Counter, defaultdict
from itertools import combinations
from pathlib import Path

import geo_work as g
from flow_lineage import STAGES


def grouped(folder, cases, paths, last, check):
    """Condition on topology under a single fixed founder and continuation."""
    comparisons = []
    data = []
    for stage, t in enumerate(STAGES[:-1]):
        start = STAGES[stage]
        end = STAGES[-1]
        grouped_paths = defaultdict(list)
        for c in cases:
            for a in g.ACTION:
                key = paths[c, a][t]["topology"]
                grouped_paths[c, key].append(a)
        for (c, k), arms in grouped_paths.items():

            def after(a, t, c=c):
                return last[c, a, paths[c, a][t]["snapshot"]]

            changes = {
                m: [int(after(a, end)[m]) - int(after(a, start)[m]) for a in arms]
                for m in ("session", "production", "replay", "paid")
            }

            def values(field, steps, c=c, arms=arms):
                return len({tuple(paths[c, a][j][field] for j in steps) for a in arms})

            data.append(
                {
                    "case": c,
                    "stage": t,
                    "topology": k,
                    "size": len(arms),
                    "arms": ",".join(arms),
                    "witnesses": values("witness", [t]),
                    "sources": values("source", [t]),
                    "prices": values("literal", [t]),
                    "price_paths": values("literal", STAGES[stage + 1 :]),
                    "witness_paths": values("witness", STAGES[stage + 1 :]),
                    "terminal_prices": values("literal", [end]),
                    **{m + "_range": max(v) - min(v) for m, v in changes.items()},
                }
            )
        rows = [r for r in data if r["stage"] == t]
        comparisons.append(
            {
                "stage": t,
                "groups": len(rows),
                "branches": sum(r["size"] for r in rows),
                **{
                    k + "_variable": sum(r[k] > 1 for r in rows)
                    for k in (
                        "size",
                        "witnesses",
                        "sources",
                        "prices",
                        "price_paths",
                        "witness_paths",
                        "terminal_prices",
                    )
                },
                **{
                    m + "_variable": sum(r[m + "_range"] > 0 for r in rows)
                    for m in ("session", "production", "replay", "paid")
                },
            }
        )
    g.store(folder / "classes.tsv", g.table(data), check)
    g.store(folder / "classes_summary.tsv", g.table(comparisons), check)


def analyze(folder, check):
    pins = g.read(folder / "audit.json")["tables"]

    def read(name):
        p = folder / f"{name}.tsv"
        g.require(g.digest(p) == pins[name], "lineage digest")
        return g.tsv(p)

    paths = defaultdict(dict)
    for r in read("commits"):
        paths[r["case"], r["candidate_id"]][r["stage"]] = r
    for (_, a), d in paths.items():
        if a == "hold":
            d["action"] = d["prefix"]
    last = {}
    for e in read("events"):
        if e["event"] != "profile":
            last[e["case"], e["candidate_id"], e["owner"]] = e

    def changed(x, y, k):
        return any(a[k] != b[k] for a, b in zip(x, y, strict=True))

    def meter(case, a):
        p = paths[case, a]
        x = last[case, a, p["arrival"]["snapshot"]]
        y = last[case, a, p["search4"]["snapshot"]]
        return {
            k: int(y[k]) - int(x[k])
            for k in ("session", "production", "replay", "paid")
        }

    totals = defaultdict(Counter)
    cases = sorted({k[0] for k in paths})
    grouped(folder, cases, paths, last, check)
    for c in cases:
        paid = {a: meter(c, a) for a in g.ACTION}
        for a, b in combinations(g.ACTION, 2):
            x = [paths[c, a][s] for s in STAGES]
            y = [paths[c, b][s] for s in STAGES]
            for i, stage in enumerate(STAGES[:-1]):
                if x[i]["literal"] != y[i]["literal"]:
                    continue
                key = (
                    "identical_witness"
                    if x[i]["witness"] == y[i]["witness"]
                    else (
                        "same_topology"
                        if x[i]["topology"] == y[i]["topology"]
                        else "distinct_topology"
                    )
                )
                t = totals[stage, key]
                t["pairs"] += 1
                t["same_source"] += x[i]["source"] == y[i]["source"]
                t["next_score_diff"] += x[i + 1]["literal"] != y[i + 1]["literal"]
                for k in ("literal", "ua", "topology", "witness"):
                    t[k + "_path_diff"] += changed(x[i + 1 :], y[i + 1 :], k)
                t["end_diff"] += x[-1]["literal"] != y[-1]["literal"]
                if i == 1:
                    for m, v in paid[a].items():
                        t[m + "_diff"] += v != paid[b][m]
                        t[m + "_max"] = max(t[m + "_max"], abs(v - paid[b][m]))
    cols = list(dict.fromkeys(k for row in totals.values() for k in row))
    rows = [
        dict(stage=s, matched=k, **{t: cnt.get(t) for t in cols})
        for (s, k), cnt in sorted(totals.items())
    ]
    g.store(folder / "continuations.tsv", g.table(rows), check)
    print(folder, g.digest(folder / "continuations.tsv"))


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("folder", type=Path)
    parser.add_argument("--check", action="store_true")
    a = parser.parse_args()
    analyze(a.folder, a.check)
