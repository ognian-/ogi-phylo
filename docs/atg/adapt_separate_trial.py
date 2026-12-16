"""Measure nomination robustness to different LP solutions and convex mixtures."""

import argparse
import json
from fractions import Fraction as F
from pathlib import Path

import adapt_face_bank as bank
import flow_shape_check as oracle
import numpy as np
from adapt_separate import PANELS, Native
from adapt_separate_points import decode
from flow_records import require, table
from response_records import encode
from scipy.optimize import linprog

LABELS = ("old", "post", "spread", "hold1", "hold2", "hold3", "hold4")
TURN = 11


def controls(points):
    old, post, spread = points[:3]
    coords = set(old) | set(post) | set(spread)
    yield "old", old
    yield "post", post
    yield "mean", {i: F(old.get(i, 0) + post.get(i, 0), 2) for i in coords}
    yield "envelope", {i: max(old.get(i, 0), post.get(i, 0)) for i in coords}
    yield "spread", spread
    yield "mean3", {i: F(sum(p.get(i, 0) for p in points[:3]), 3) for i in coords}
    yield "envelope3", {i: max(p.get(i, 0) for p in points[:3]) for i in coords}


def margin(row, point):
    factors = row["factors"]
    paid = sum(w * point.get(i, 0) for i, w in factors)
    return F(row["rhs"] - paid, max(w for _, w in factors))


def fractions(values):
    mass = [F(float(v)).limit_denominator(10**7) if v > 1e-10 else F(0) for v in values]
    total = sum(mass)
    return {i: p / total for i, p in enumerate(mass) if p}


def mix(gaps):
    # The dual and primal probability measures are independently rounded,
    # normalized and checked over the complete finite matrix.
    g = np.array(gaps, dtype=float)
    n, m = g.shape
    r = linprog(
        np.r_[np.zeros(m), 1],
        np.c_[g, -np.ones(n)],
        np.zeros(n),
        [np.r_[np.ones(m), 0]],
        [1],
        bounds=[(0, None)] * m + [(None, None)],
        method="highs-ds",
    )
    require(r.success, r.message)
    p = fractions(-r.ineqlin.marginals)
    q = fractions(r.x[:-1])
    require(sum(p.values()) == sum(q.values()) == 1, "probabilities")
    lower = min(sum(w * gaps[i][j] for i, w in p.items()) for j in range(m))
    upper = max(sum(w * row[j] for j, w in q.items()) for row in gaps)
    require(0 <= upper - lower < F(1, 10000), "imprecise finite game")
    return {
        "lower": str(lower),
        "upper": str(upper),
        "row_weights": [[i, str(w)] for i, w in p.items()],
        "point_weights": [[j, str(w)] for j, w in q.items()],
    }


def audit(source, batches):
    # Canonicalize by order of first appearance, with UA first. An independent
    # Sankoff table can then serve every occurrence of the same pattern.
    g = oracle.native(source)
    obs = oracle.parse_tree(g)[0]
    changes = [dict(obs[name]) for name in sorted(obs)]
    ref = [1 << b"ACGT".index(x) for x in g.reference.upper()]
    stats = []
    for n in range(4, 8):
        patterns = {}
        rows = []
        for batch in batches:
            for row in batch:
                if n != len(row["ranks"]):
                    continue
                ids = []
                weights = []
                for site, weight in row["factors"]:
                    a = ref[site - 1]
                    k = {a: 0}
                    names = [changes[i].get(site, a) for i in row["ranks"]]
                    canonical = tuple(k.setdefault(c, len(k)) for c in names)
                    ids.append(patterns.setdefault(canonical, len(patterns)))
                    weights.append(weight)
                rows.append((ids, weights, row["rhs"]))
        if not rows:
            continue
        x = np.array(list(patterns)).T
        costs = np.column_stack(
            [
                oracle.sankoff(x[:, j : j + 16], [0] * x[:, j : j + 16].shape[1])
                for j in range(0, len(patterns), 16)
            ]
        )
        excess = (costs - x.max(axis=0)).astype(np.int16).T.copy()
        require(np.all(excess >= 0), "negative excess")
        for ids, weights, rhs in rows:
            require(
                (np.asarray(weights, dtype=np.int16) @ excess[ids]).min() == rhs,
                "Sankoff mismatch",
            )
        stats.append([n, len(rows), len(patterns), len(costs)])
    return stats


def evaluate(case, method, rows, point, points):
    gaps = [[margin(row, p) for p in points] for row in rows]
    price = [margin(row, point) for row in rows]
    require(all(v > 0 for v in price), "unviolated row")
    out = {"case": case, "method": method, "rows": len(rows)}
    if not rows:
        return out, None
    top = sorted(range(len(rows)), key=lambda i: -price[i])[:32]
    supported = [min(r) > 0 for r in gaps]
    game = mix(gaps)
    out.update(
        old_post=sum(min(r[:2]) > 0 for r in gaps),
        spread=sum(r[2] > 0 for r in gaps),
        held=sum(min(r[3:]) > 0 for r in gaps),
        all7=sum(supported),
        top_all7=sum(supported[i] for i in top),
        best_single=str(max(map(min, gaps))),
        mixture=game["lower"],
        active_rows=len(game["row_weights"]),
        strongest_held=str(max(min(r[3:]) for r in gaps)),
    )
    return out, game


def experiment(folder, out, binary, case):
    dst = out / case
    dst.mkdir()
    native = Native(case, binary)
    points = []
    for label in LABELS:
        raw = json.loads((folder / case / (label + ".json")).read_text())
        require(raw["case"] == case and raw["label"] == label, "point identity")
        points.append({k: v for k, v in decode(raw["point"]).items() if type(k) == int})
    batches = {}
    summary = []
    for method, point in controls(points):
        rows = native.separate(point, TURN)
        batches[method] = rows
        info, game = evaluate(case, method, rows, point, points)
        info.update(work=sum(s["discovery"] + s["rebuild"] for s in native.stats))
        summary.append(info)
        (dst / f"{method}.json").write_text(json.dumps(rows) + "\n")
        (dst / f"{method}_check.json").write_bytes(
            encode({"game": game, "stats": native.stats})
        )
        print(
            case,
            method,
            len(rows),
            info.get("all7"),
            info.get("best_single"),
            info.get("mixture"),
            flush=True,
        )
    stats = audit(native.source, list(batches.values()))
    require(sum(s[1] for s in stats) == sum(map(len, batches.values())), "checked rows")
    (dst / "checked.json").write_bytes(
        encode(
            {
                "Sankoff": stats,
                "runner": native.pin,
                "labels": LABELS,
                "turn": TURN,
                "panels": PANELS,
            }
        )
    )
    print(case, stats, flush=True)
    return summary


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("points", type=Path)
    cli.add_argument("runner", type=Path)
    cli.add_argument("out", type=Path)
    args = cli.parse_args()
    args.out.mkdir(parents=True)
    data = [
        s
        for name in bank.CASES
        for s in experiment(args.points, args.out, args.runner, name)
    ]
    cols = {k: None for row in data for k in row}
    table(args.out / "summary.tsv", [cols | row for row in data])
