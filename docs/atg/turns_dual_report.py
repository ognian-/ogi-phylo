"""Audit matched menu lengths, exact score floors, and paired held-out summaries."""

import argparse
import json
from pathlib import Path
from statistics import mean, median

from alternatives_dual import save
from foundry_face import digest, require


def inspect(f, tag):
    scored = json.loads((f / (tag + "-grade.json")).read_bytes())
    stamp = f / (tag + "-freeze.json")
    frozen = json.loads(stamp.read_bytes())
    require(
        digest(stamp) == scored["freeze"] and scored["initial"] == frozen["v"],
        "freeze mismatch",
    )
    quota = frozen["slots"]
    rows = frozen["panels"]
    index = {}
    for info in scored["rows"]:
        policy = info["policy"]
        slot = info["k"]
        fold = info["fold"]
        rank = rows[fold]["choices"][policy]
        require(len(rank) == len(set(rank)) == max(quota) and slot in quota, "quota")
        keys = (fold, policy, slot)
        require(keys not in index, "duplicate refit")
        value = info["v"]
        exact = info["exact"]
        floor = exact["n"] / exact["d"]
        require(floor > int(value - 1e-5) and floor < value + 1e-5, "arithmetic bound")
        require(value >= scored["initial"] - 1e-5, "negative gain")
        index[keys] = info
    return scored["initial"], index, scored["cpu"]


def combine(f, labels):
    results = {}
    for tag in labels:
        v, rows, cpu = inspect(f, tag)
        print(tag, "base", v, "CPU", round(cpu, 2))
        for (fold, p, k), row in rows.items():
            label = tag.removesuffix("-ablate")
            key = (label, fold, k)
            item = results.setdefault(key, {})
            require(p not in item, "policy collision")
            item[p] = row["v"] - v
    return results


def overview(results, reference="harmonic"):
    keys = set().union(*(row.keys() for row in results.values()))
    report = []
    for arm in sorted(keys):
        keep = {k: v for k, v in results.items() if arm in v and reference in v}
        scores = [v[arm] for v in keep.values()]
        diff = [v[arm] - v[reference] for v in keep.values()]
        if not scores:
            continue
        row = {
            "arm": arm,
            "cells": len(scores),
            "sum": sum(scores),
            "median": median(diff),
            "higher": sum(v > 1e-7 for v in diff),
            "lower": sum(v < -1e-7 for v in diff),
            "best": sum(v[arm] >= max(v.values()) - 1e-7 for v in keep.values()),
        }
        for q in sorted({k[-1] for k in keep}):
            row[str(q)] = mean(v[arm] for k, v in keep.items() if k[-1] == q)
        report.append(row)
        print(arm, " ".join(str(round(v, 7)) for v in list(row.values())[1:]))
    return report


if __name__ == "__main__":
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("folder", type=Path)
    p.add_argument("label")
    p.add_argument("sources", nargs="+")
    p.add_argument("--reference", default="harmonic")
    a = p.parse_args()
    values = combine(a.folder, a.sources)
    output = overview(values, a.reference)
    save(
        a.folder / (a.label + "-overview.json"),
        {
            "ref": a.reference,
            "summary": output,
            "prices": [[*keys, row] for keys, row in values.items()],
        },
    )
