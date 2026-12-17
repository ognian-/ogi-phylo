"""Founder-paired precision, retrieval, calibration, conditional timing and value tests."""

from functools import lru_cache

import numpy as np
from frontier_actions import require
from horizons_race_events import KINDS, SEED
from horizons_race_fit import DECOMPOSE

ACCESS = (*DECOMPOSE, "current", "projected")


@lru_cache(maxsize=32)
def counts(n):
    return np.random.default_rng(SEED).multinomial(n, np.ones(n) / n, 5000)


def ci(values):
    return [float(v) for v in np.quantile(values, [0.025, 0.975])]


def bounds(values):
    v = np.asarray(values, float)
    return ci(counts(len(v)) @ v)


def fractional(value, actual, k=3):
    """Credit top k with uniform random ties, including when every score is equal."""
    if len(value) <= k:
        return float(sum(actual))
    cutoff = np.partition(value, -k)[-k]
    equal = value == cutoff
    above = value > cutoff
    return float(actual[above].sum() + (k - above.sum()) * actual[equal].mean())


def retrieval(y, c, p, a):
    """Aggregate one founder, two paired interventions, and one nomination set."""
    require(y.shape == c.shape == p.shape == a.shape and y.shape[0] == 2, "layout")
    touched = y > 0
    yes = p[touched]
    no = p[~touched]
    diff = yes[:, None] - no[None, :]
    credit = np.array([fractional(v, g) for v, g in zip(a, c, strict=True)])
    delta = (touched[1].astype(int) - touched[0]) * (p[1] - p[0])
    discordant = touched[0] != touched[1]
    return np.array(
        [
            y.size,
            touched.sum(),
            np.square(p - touched).sum(),
            (diff > 0).sum() + 0.5 * (diff == 0).sum(),
            diff.size,
            discordant.sum(),
            (delta > 0).sum() + 0.5 * ((delta == 0) & discordant).sum(),
            c.sum(),
            credit.sum(),
            np.abs(c - a).sum(),
            a.sum(),
            p.sum(),
            np.abs((c[1].sum() - c[0].sum()) - (a[1].sum() - a[0].sum())),
        ],
        float,
    )


def compare(x, b, j, k):
    """Ratio difference with joint resampling of all joins and interventions in a founder."""
    if x[:, k].sum() == 0:
        return ["", "", "", ""]
    require(np.array_equal(x[:, k], b[:, k]), "unmatched predictions")
    n = counts(len(x))
    top = x[:, j] - b[:, j]
    weight = n @ x[:, k]
    ok = weight > 0
    return [
        x[:, j].sum() / x[:, k].sum(),
        top.sum() / x[:, k].sum(),
        *ci((n @ top)[ok] / weight[ok]),
    ]


def summaries(rows, scores):
    """Compare access and mass against direct conditional fitting at matched support."""
    outputs = []
    tempo = []
    for kind in ("all", *KINDS):
        measures = {m: [] for m in ACCESS}
        realized = []
        for q in rows:
            names = [
                p
                for p, k in zip(q["names"], q["kinds"], strict=True)
                if kind in (k, "all")
            ]
            now = [
                [scores[(q["group"], q["case"], q["period"], i, p)] for p in names]
                for i in (0, 1)
            ]
            y, c = (
                np.array([[o[k].get(p, 0) for p in names] for o in q["outcomes"]])
                for k in ("touch", "credited")
            )
            realized.extend(int(t) for t in y.ravel() if t)
            if not names:
                for m in ACCESS:
                    measures[m].append(np.zeros(13))
                continue
            for m in ACCESS:
                p, a = (
                    np.array([[float(r[m + suffix]) for r in side] for side in now])
                    for suffix in ("_p", "_v")
                )
                measures[m].append(retrieval(y, c, p, a))
        tempo.append(
            {"kind": kind, **{f"tick{i}": realized.count(i) for i in range(1, 7)}}
        )
        reference = np.array(measures["direct"])
        for m in ACCESS:
            x = np.array(measures[m])
            agg = x.sum(0)
            output = {
                "kind": kind,
                "method": m,
                "pairs": int(agg[0]),
                "hits": int(agg[1]),
                "predicted_hits": agg[11],
                "exclusive": int(agg[5]),
                "credits": agg[7],
                "predicted_credit": agg[10],
                "top3_mass": agg[8],
                "margin_mae": x[:, 12].mean(),
            }
            for label, i, j in [
                ("auc", 3, 4),
                ("brier", 2, 0),
                ("exclusive_acc", 6, 5),
                ("top3", 8, 7),
                ("credit_mae", 9, 0),
            ]:
                for suffix, value in zip(
                    ("", "_delta", "_lo", "_hi"),
                    compare(x, reference, i, j),
                    strict=True,
                ):
                    output[label + suffix] = value
            outputs.append(output)
    return outputs, tempo


def selected(q, m):
    return q["outcomes"][int(q["votes"][m]["first"])]


def price(q, m):
    return selected(q, m)["price"]


def effect(rows, method, baseline):
    changes = np.array([price(q, baseline) - price(q, method) for q in rows])
    lo, hi = bounds(changes)
    return {
        "method": method,
        "control": baseline,
        "n": len(rows),
        "disagree": sum(
            q["votes"][baseline]["first"] != q["votes"][method]["first"] for q in rows
        ),
        "wins": int(sum(changes > 0)),
        "ties": int(sum(changes == 0)),
        "losses": int(sum(changes < 0)),
        "gross": int(sum(changes[changes > 0])),
        "harm": -int(sum(changes[changes < 0])),
        "net": int(sum(changes)),
        "lo": lo,
        "hi": hi,
    }


def totals(rows, m):
    chosen = [selected(q, m) for q in rows]
    return {
        "method": m,
        "n": len(rows),
        "ones": sum(int(q["votes"][m]["first"]) for q in rows),
        **{
            k: sum(v[k] for v in chosen)
            for k in (
                "price",
                "floor",
                "jobs",
                "total",
                "full",
                "retained",
                "spent",
                "producer",
                "proof_work",
                "verify",
                "other",
                "saving",
                "unassigned",
            )
        },
        "covered": sum(sum(v["credited"].values()) for v in chosen),
        "regret": sum(
            price(q, m) - min(v["price"] for v in q["outcomes"]) for q in rows
        ),
        "start": sum(q["start"] for q in rows),
        "reserve": len(rows) * 4000000,
        "scoring": sum(q["work"] for q in rows),
        "admissible": sum(q["admissible"] for q in rows),
    }


def difference(pair):
    return pair[1] - pair[0]


def explain(q, m):
    """Offline swap with known outcomes in one summand. Never used to choose paid actions."""
    vote = q["votes"][m]
    missed = difference([o["unassigned"] for o in q["outcomes"]])
    credited = difference([sum(o["credited"].values()) for o in q["outcomes"]])
    actual = difference([o["saving"] for o in q["outcomes"]])
    require(abs(missed + credited - actual) < 1e-8, "gain drift")
    predicted = float(vote["margin"])
    remainder = float(vote["other1"]) - float(vote["other0"])
    nomination = predicted - remainder

    def choose(x):
        return q["outcomes"][int((x if abs(x) > 1e-8 else int(vote["gap"])) > 0)][
            "price"
        ]

    return {
        "group": q["group"],
        "period": q["period"],
        "case": q["case"],
        "method": m,
        "gap": vote["gap"],
        "greedy": vote["greedy"],
        "estimated": predicted,
        "actual": actual,
        "credit": credited,
        "unassigned": missed,
        "credit_hat": nomination,
        "unassigned_hat": remainder,
        "price": price(q, m),
        "greedy_price": price(q, "greedy4"),
        "truth_credit": choose(credited + remainder),
        "truth_unassigned": choose(nomination + missed),
        "truth_both": min(o["price"] for o in q["outcomes"]),
    }
