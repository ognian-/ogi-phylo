"""Cross-grade frozen coherent projections and audit positive slack at the two endpoints."""

import argparse
import json
from pathlib import Path

import numpy as np
from alternatives_dual import save
from futures_dual_union import matrix, offers
from stitches_branch import panel


def grade(rows, x):
    m, b = matrix(rows)
    hit = (m @ x.T < b[:, None]).any(axis=0)
    singles = np.zeros(len(x), bool)
    free = np.zeros(len(x), bool)
    for row in rows:
        if len(row) == 2:
            singles |= x[:, row[0]].sum(axis=1) < row[1]
        else:
            q = np.array(
                [x[:, k].sum(axis=1) - v for k, v in zip(*row[:2], strict=True)]
            )
            singles |= (q < 0).any(axis=0)
            free |= (q == 0).all(axis=0)
    return {
        "n": len(x),
        "hits": int(hit.sum()),
        "primitive": int((singles & hit).sum()),
        "both_tight": int((free & ~singles).sum()),
        "positive_fee_only": int((hit & ~singles & ~free).sum()),
    }


def prefix(stats, limit):
    cost = n = hits = 0
    for row in stats:
        tests = row["pairs"][0]
        if cost + tests > limit:
            break
        cost += tests
        n += 1
        hits = row["covered"]
    return {"steps": n, "pairs": cost, "hits": hits}


def run(root, branch):
    groups = {}
    for name in ["d2", "d3", "d4", "five", "hot"]:
        paths = (
            [branch / "hot.point"]
            if name == "hot"
            else [branch / (name + ".points"), *sorted(branch.glob(name + ".*.points"))]
        )
        groups[name] = panel(paths)[:, :667]
    menu = {}
    for g in [
        "warm",
        "signed",
        "first",
        "stage",
        "second",
        "flex",
        "seed3",
        "initial",
        "d3",
        "d4",
        "high",
        "square3",
        "more",
    ]:
        if (root / (g + ".json")).exists():
            menu[g] = [g]
    menu["trained2"] = ["first", "stage", "flex"]
    menu["issued"] = ["initial", "d3", "d4", "high", "square3"]
    menu["full"] = menu["issued"] + ["more"]
    results = {}
    for name, members in menu.items():
        rows = offers(root, members)
        if not rows:
            continue
        scores = {k: grade(rows, x) for k, x in groups.items()}
        results[name] = {"n": len(rows), "scores": scores}
        print(
            name,
            len(rows),
            *[r["hits"] for r in scores.values()],
            "fee",
            *[r["positive_fee_only"] for r in scores.values()],
        )
    for name in ["warm", "signed", "stage", "uniform", "seed3", "d4", "fresh"]:
        stats = json.loads((root / (name + ".stats")).read_text())
        print(name, len(stats), sum(s["pairs"][0] for s in stats), stats[-1]["cpu"])
    controls = {}
    for name in ["uniform", "warm", "forward", "uniformrev", "reverse", "signed"]:
        stats = json.loads((root / (name + ".stats")).read_bytes())
        controls[name] = prefix(stats, 9976450)
        print(name, controls[name])
    save(root / "prefix.json", controls)
    save(root / "grade.json", results)


if __name__ == "__main__":
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("root", type=Path)
    p.add_argument("branch", type=Path)
    ns = p.parse_args()
    run(ns.root, ns.branch)
