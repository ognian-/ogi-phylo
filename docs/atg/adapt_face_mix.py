"""Compare equally sparse shape bundles on observed and unseen price vectors."""

import argparse
import json
from fractions import Fraction
from pathlib import Path

import numpy as np
from adapt_face import record
from adapt_face_bank import CASES
from flow_records import require
from response_records import table
from scipy.optimize import linprog


def scores(shapes, points):
    # Scaling by a row's largest site factor puts the candidates on equal
    # per-site capacity. This normalization affects ranking only.
    return np.array(
        [
            [
                (q["rhs"] - sum(x.get(i, 0) * v for i, v in q["factors"]))
                / max(v for i, v in q["factors"])
                for x in points
            ]
            for q in shapes
        ],
        float,
    )


def saddle(g):
    m, n = g.shape
    # Minimize the largest average gap over convex combinations of points.
    # The dual values are the maximizing mixture over candidate rows.
    p = linprog(
        np.r_[np.zeros(n), 1],
        np.c_[g, -np.ones(m)],
        np.zeros(m),
        np.r_[np.ones(n), 0][None, :],
        [1],
        bounds=[(0, None)] * n + [(None, None)],
        method="highs-ds",
    )
    require(p.success, p.message)
    w = -p.ineqlin.marginals
    require(abs(w.sum() - 1) < 1e-7 and w.min() >= -1e-8, "negative mass")
    require(
        abs((w @ g).min() - p.fun) < 1e-6 and abs((g @ p.x[:-1]).max() - p.fun) < 1e-6,
        "saddle gap",
    )
    return w, p.fun


def rankings(g):
    mix, _ = saddle(g)
    count = int((mix > 1e-9).sum())
    for name, q in [
        ("initial", g[:, 0]),
        ("latest", g[:, -1]),
        ("average", g.mean(axis=1)),
        ("minimum", g.min(axis=1)),
    ]:
        weight = np.zeros(len(q))
        weight[np.argsort(-q, kind="stable")[:count]] = 1 / count
        yield name, weight
    yield "mixture", mix


def site_point(pairs):
    return {i: float(Fraction(v)) for i, v in pairs if type(i) is int}


def grade(name, path, held):
    points = list(map(site_point, json.loads((path / "points.json").read_text())))
    stages = json.loads((path / "steps.json").read_text())
    shapes = json.loads((path / "shapes.json").read_text())
    require(len(stages) + 1 == len(points), "incomplete history")
    alternates = []
    for i in range(1, 5):
        d = json.loads((held / name / f"hold{i}.json").read_text())
        alternates.append(site_point(d["point"]))
    g = scores(shapes, points + alternates)
    bundles = []
    rows = []
    for i, stage in enumerate(stages):
        k = stage["rows"]
        train = g[:k, : i + 1]
        answer = g[:k, i + 1]
        external = g[:k, -4:]
        require(abs(answer.max() - stage["margin"]) < 1e-5, "full-face point")
        slots = stage["mixture"]
        require(all(0 <= j < k and w >= 0 for j, w in slots), "invalid mixture")
        require(abs(sum(w for _, w in slots) - 1) < 1e-6, "unbalanced mixture")
        require(
            abs(sum(answer[j] * w for j, w in slots) - stage["margin"]) < 1e-5,
            "face complementarity",
        )
        weights = {}
        for policy, w in rankings(train):
            weights[policy] = [[int(j), float(w[j])] for j in np.flatnonzero(w > 1e-9)]
            rows.append(
                {
                    "case": name,
                    "step": i,
                    "rows": k,
                    "policy": policy,
                    "count": len(weights[policy]),
                    "min_train": float((w @ train).min()),
                    "min_test": float((w @ external).min()),
                    "avg_test": float((w @ external).mean()),
                    "all_test": int((w @ external).min() > 1e-8),
                    "adversary": float(w @ answer),
                    "face_margin": stage["margin"],
                }
            )
        bundles.append(weights)
    return rows, bundles


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("face", type=Path)
    parser.add_argument("held", type=Path)
    parser.add_argument("out", type=Path)
    args = parser.parse_args()
    args.out.mkdir(parents=True)
    stats = []
    for case in CASES:
        rows, bundles = grade(case, args.face / case, args.held)
        record(args.out / f"{case}.json", bundles)
        stats.extend(rows)
    table(args.out / "mixtures.tsv", stats)


if __name__ == "__main__":
    main()
