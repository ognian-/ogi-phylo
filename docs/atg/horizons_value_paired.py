"""Exploratory paired contrast fit after observing the main trial."""

import argparse
from collections import defaultdict
from pathlib import Path

import numpy as np
from alternatives_rights import read_rows, verify_pins
from construct_panel_donors import seal
from frontier_actions import require
from horizons_value_fit import GRID, history
from horizons_value_policy import geometry
from reversals_panel_grade import interval
from stitches_rights import owner, save


def design(x0, x1):
    """Odd differences, including context interactions. No future measurements."""
    z = geometry(x1) - geometry(x0)
    context = np.column_stack(
        (
            (x0[:, 3:5] == 0).sum(axis=1) - 1,
            np.log1p(x0[:, 5:7].sum(1)) - 1,
            np.log1p(x0[:, [7, 12, 17, 22]].sum(1)) - 1,
        )
    )
    return np.column_stack((z, *(z * v[:, None] for v in context.T)))


def train(q):
    pairs = defaultdict(dict)
    for r in read_rows(q / "training.tsv"):
        pairs[r["cohort"], r["alignment"], r["prefix"], r["jobs"]][int(r["side"])] = r
    joint = [v for v in pairs.values() if len(v) == 2]
    x0, x1 = [
        np.array([list(map(int, p[i]["features"].split(","))) for p in joint], float)
        for i in range(2)
    ]
    y = np.array([int(p[1]["gain"]) - int(p[0]["gain"]) for p in joint])
    labels = np.column_stack((y, np.sign(y)))
    h = np.array([int(p[1]["jobs"]) for p in joint])
    z = design(x0, x1)
    scale = np.maximum(0.25, np.mean(z**2, axis=0) ** 0.5)
    z = z / scale

    def fit(z, y):
        return np.linalg.solve(z.T @ z + 96 * np.eye(z.shape[1]), z.T @ y)

    base = fit(z, labels)
    results = {}
    for j in GRID:
        use = h == j
        results[j] = (base + fit(z[use], (labels - z @ base)[use])) / scale[:, None]
        print(j, int(use.sum()))
    return results


def score(root, tag, model):
    q = root / "value" / tag
    panel = root / "panel" if tag == "short" else root / "panel/long"
    votes = {}
    for r in read_rows(q / "votes.tsv"):
        k = owner(r)
        p = r["prefix"]
        m = history(panel / "live" / k[0] / k[1] / p, p)[-1]
        z = design(*[np.array([m.inputs(i)], float) for i in range(2)])
        votes[*k, p] = (z @ model[int(r["jobs"])])[0]
    routes = {(*owner(r), r["method"]): r for r in read_rows(q / "routes.tsv")}
    accounts = {(*owner(r), r["policy"]): r for r in read_rows(panel / "accounts.tsv")}
    period = 1 if tag == "short" else 3
    rows = []
    for g, c in sorted({k[:2] for k in votes}):
        for i, name in enumerate(("contrast", "sign")):
            first = votes[g, c, "01"][i]
            p = "01" + str(int(first > 0)) * period
            review = votes[g, c, p][i]
            for label, last in (("fixed", first), ("review", review)):
                full = p + str(int(last > 0)) * period
                end = accounts[g, c, full]
                rows.append(
                    {
                        "horizon": tag,
                        "group": g,
                        "case": c,
                        "method": name + "_" + label,
                        "policy": full,
                        "first": first,
                        "second": review,
                        "score": int(end["score"]),
                        "lower": int(end["floor"]),
                        "work": int(end["total"]),
                        "price": int(routes[g, c, "price_fixed"]["score"]),
                        "native": int(routes[g, c, "native_review"]["score"]),
                    }
                )
    totals = []
    for g, m in sorted({(r["group"], r["method"]) for r in rows}):
        selection = [r for r in rows if r["group"] == g and r["method"] == m]
        n = len(selection)
        require(n == (64 if g == "base" else 16), "pilot coverage")
        draw = np.random.default_rng(7719467).integers(0, n, (5000, n))
        totals.append(
            {
                "horizon": tag,
                "group": g,
                "method": m,
                **{
                    field: sum(r[field] for r in selection)
                    for field in ("score", "lower", "work")
                },
                **interval([r["price"] - r["score"] for r in selection], draw),
                "vs_native": sum(r["native"] - r["score"] for r in selection),
            }
        )
    return rows, totals


def run(root, check):
    q = root / "value"
    files = [q / "training.json", q / "short/results.json", q / "long/results.json"]
    for f in files:
        verify_pins(f)
    model = train(q)
    reports = [score(root, t, model) for t in ("short", "long")]
    for i, name in enumerate(("paired_routes", "paired")):
        path = q / f"{name}.tsv"
        save(path, reports[0][i] + reports[1][i], check)
        files.append(path)
    seal(q / "paired.json", [Path(__file__).resolve(), *files], check)


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("archive", type=Path)
    cli.add_argument("--check", action="store_true")
    args = cli.parse_args()
    run(args.archive.resolve(), args.check)
