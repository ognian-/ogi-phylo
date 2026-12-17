"""One fixed purchase rule and signed two-challenger rank contrasts."""

import json

import numpy as np
from alternatives_race_contrast import SHARED, split
from alternatives_race_model import ARMS, CAPS, CASES, estimate
from frontier_actions import read, require
from preserve_fit import contrast, evaluate
from preserve_fit import load as baseline
from preserve_race_model import priority, requests
from survive_predict import read_rows

SEED = 7719457
RANKERS = ("price-rank", "linear", "incidence", "shrunk", "full", "shuffle", "paired")
METHODS = ("single", "leader", "price", *RANKERS)


def previous(w):
    return w.parent / "atg-alternatives.IorJGfXi"


def coefficients(w):
    return w.parent / "atg-preserve.NpNf9xFy/fit/coefficients.npz"


def opening(w, roster):
    """Only initial work, floor status and score from the new case are required."""
    old = previous(w)
    eligible = [
        r
        for r in read_rows(old / "panel/roster.tsv")
        if bool(r["floor"]) == bool(roster["floor"])
    ]

    def distance(r):
        return (
            abs(int(r["work"]) - int(roster["work"])) / 1e5
            + abs(int(r["admission"]) - int(roster["admission"])) / 50
        )

    ids = {x["case"] for x in sorted(eligible, key=distance)[:9]}
    rows = [r for r in read_rows(old / "panel/prefix.tsv") if r["case"] in ids]
    require(ids and len(rows) == len(ids) * len(ARMS), "insufficient history")
    return {
        a: int(np.median([int(r["work"]) for r in rows if r["arm"] == a])) for a in ARMS
    }


def design(model, x):
    """Under a swap, incumbent and average are fixed, all features change sign."""
    z = contrast(np.asarray(x, float), model["center"], model["scale"], 6)
    require(
        z.shape == (2, 39) and np.array_equal(z[0, list(SHARED)], z[1, list(SHARED)]),
        "incoherent pair",
    )
    side = ~np.isin(np.arange(z.shape[1]), SHARED)
    diff = z[0, side] - z[1, side]
    base = z[0, ~side]
    return np.r_[diff, np.outer(base, diff).ravel() / np.sqrt(len(base))]


def fit(w):
    """Train only against paired margins of the last sealed cohort at the primary cap."""
    old = previous(w)
    model = baseline(coefficients(w))["retain"]
    data = {
        (r["case"], r["arm"]): {
            k: json.loads(v) for k, v in r.items() if k not in ("case", "arm")
        }
        for r in read_rows(old / "race/features.tsv")
    }
    actual = {
        (r["case"], r["parent"]): int(r["actual"])
        for r in read_rows(old / "race/candidates.tsv")
        if r["cap"] == "256"
    }
    design_rows, targets = [], []
    for c in CASES:
        paid = {a: data[c, a] for a in ARMS}
        items = [
            r
            for r in requests(c, paid, paid["shared"]["bootstrap"], 256)
            if r["action"] == "retain"
        ]
        if not items:
            continue
        x = [r["x"] for r in items]
        scores = evaluate(model, x)["linear"][:, 0]
        estimated = scores[0] - scores[1]
        gap = actual[c, items[0]["arm"]] - actual[c, items[1]["arm"]]
        for sign in (-1, 1):
            design_rows.append(sign * design(model, x))
            targets.append(sign * (gap - estimated))
    d = np.asarray(design_rows)
    require(len(d) == 108 and np.isfinite(d).all(), "bad training market")
    gram = d @ d.T
    penalty = np.trace(gram) / 8
    fit = d.T @ np.linalg.solve(gram + penalty * np.eye(len(gram)), targets)
    return {"founders": len(d) // 2, "ridge": float(penalty), "weights": fit.tolist()}


def load(w):
    bank = [
        {k: v if k in ("case", "arm") else int(v) for k, v in x.items()}
        for x in read_rows(previous(w) / "race/timing.tsv")
    ]
    model = baseline(coefficients(w))["retain"]
    return (model, np.asarray(read(w / "race/paired.json")["weights"])), bank


def score(models, items):
    model, weights = models
    x = [r["x"] for r in items]
    pieces = split(model, x)
    raw = evaluate(model, x)
    base = raw["linear"][:, 0]
    full = raw["residual"][:, 0]
    impact = np.clip(0.5 * (design(model, x) @ weights), -1, 1)
    return {
        "price-rank": -np.array([r["gap"] for r in items]),
        "linear": base,
        "incidence": base + pieces["incidence"],
        "shrunk": base + 0.25 * (full - base),
        "full": full,
        "shuffle": raw["shuffle"][:, 0],
        "paired": base + np.array([0.5, -0.5]) * impact,
    }


def select(method, scores, eligible):
    if not eligible or method in ("single", "leader"):
        return None
    if method == "price":
        return eligible[0]
    if max(scores["linear"][i] for i in eligible) <= 0:
        return None
    return max(eligible, key=lambda j: scores[method][j])


def forecast(models, bank, c, paid, bootstrap, fee=0):
    """Use only the three observed charges and features supplied by the caller."""
    require(
        tuple(paid) == ARMS and bootstrap >= 0 and fee >= 0,
        "missing or reordered starts",
    )
    first, *others = priority(paid)
    timing = {a: estimate(bank, a, r) for a, r in paid.items()}
    cost = int(bootstrap) + int(fee) + sum(r["work"] for r in paid.values())
    expenses = [
        {"case": c, "arm": a, "leader": first, "bill": cost, **v}
        for a, v in timing.items()
    ]
    labels, decisions = [], []
    for cap in CAPS:
        room = cap * 10**6 - cost
        items = [
            r
            for r in requests(c, paid, bootstrap + fee, cap)
            if r["action"] == "retain"
        ]
        require(
            [r["arm"] for r in items] == (others if room >= 0 else []),
            "mismatched ordering",
        )
        values = score(models, items) if items else {}
        eligible = []
        for i, a in enumerate(others):
            charge = sum(timing[q]["deadline_first"] for q in (first, a))
            full = charge + sum(timing[q]["deadline_tail"] for q in (first, a))
            if room >= charge:
                eligible.append(i)
            labels.append(
                {
                    "case": c,
                    "leader": first,
                    "parent": a,
                    "cap": cap,
                    "room": room,
                    "gap": paid[a]["score"] - paid[first]["score"],
                    "deadline_first": charge,
                    "deadline_full": full,
                    "eligible": int(room >= charge),
                    **{m: float(values[m][i]) if items else "" for m in RANKERS},
                }
            )
        for m in METHODS:
            leader = ARMS[0] if m == "single" else first
            j = select(m, values, eligible)
            parent = others[j] if j is not None else ""
            decisions.append(
                {
                    "case": c,
                    "method": m,
                    "prefix": ",".join(ARMS[:1] if m == "single" else ARMS),
                    "continuation": ",".join([leader, parent] if parent else [leader]),
                    "incumbent": leader,
                    "parent": parent,
                    "cap": cap,
                }
            )
    return expenses, labels, decisions
