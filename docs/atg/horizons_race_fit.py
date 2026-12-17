"""Hierarchical forecasts of post-probe join access, attributed mass and whole-arm return."""

from collections import Counter, defaultdict

import numpy as np
from frontier_actions import require
from futures_tail_fit import SCALE, features
from futures_tail_grade import predict
from horizons_race_events import SEED
from horizons_race_graph import VARIANTS

DECOMPOSE = ("direct", *VARIANTS, "quarter", "shuffle")
SIMPLE = ("price", "gains", "greedy4", "count", "return")
METHODS = SIMPLE + DECOMPOSE


def expit(z):
    return 1 / (1 + np.exp(-np.clip(z, -32, 32)))


def normalized(w):
    return w / w.sum()


def prepare(x, w):
    center = w @ x
    sigma = np.sqrt(w @ (x - center) ** 2)
    inv = np.divide(1, sigma, out=np.zeros_like(sigma), where=sigma > 1e-8)
    z = np.clip((x - center) * inv, -5, 5)
    return np.column_stack([np.ones(len(z)), z]), center, inv


def ridge(x, y, w, penalty, mode="price", offset=None):
    """Fit direct logits/means, or one conditional Newton correction on held fixed scores."""
    w = normalized(w)
    z, center, inv = prepare(x, w)
    regularizer = penalty * np.eye(z.shape[1])
    regularizer[0, 0] = 1e-10
    beta = np.zeros(z.shape[1])
    if mode == "probability":
        for _ in range(10):
            p = expit(z @ beta)
            gradient = z.T @ (w * (y - p)) - regularizer @ beta
            beta += np.linalg.solve(
                z.T @ ((w * p * (1 - p))[:, None] * z) + regularizer, gradient
            )
    else:
        curvature = (
            w if offset is None else w * np.maximum(0.005, offset * (1 - offset))
        )
        beta = np.linalg.solve(
            z.T @ (curvature[:, None] * z) + regularizer, z.T @ (w * y)
        )
    return {"center": center.tolist(), "inv": inv.tolist(), "beta": beta.tolist()}


def evaluate(model, x):
    return (
        model["beta"][0]
        + np.clip((x - model["center"]) * model["inv"], -5, 5) @ model["beta"][1:]
    )


def group_weight(rows):
    counts = Counter((q["seed"], q["case"]) for q in rows)
    return np.array([1 / counts[q["seed"], q["case"]] for q in rows])


def duration(q):
    return int(q["period"] == 3)


def arm_context(q, i):
    a = q["arm"][i]
    return [*a, duration(q), duration(q) * a[2], duration(q) * a[12]]


def join_context(q, i):
    # The first seven states always represent the tested physical path.
    return [[*x, duration(q), duration(q) * x[2]] for x in q["joins"][i]]


def reposition(g, i):
    matrix = np.asarray(g, float).reshape((-1, 51))
    return matrix if not i else matrix[:, np.r_[21:42, 0:21, 42:51]]


def permute(keys, baseline):
    groups = defaultdict(list)
    for i, k in enumerate(keys):
        groups[k].append(i)
    rng = np.random.default_rng(SEED)
    replacement = np.arange(len(keys))
    for ids in groups.values():
        ids.sort(key=lambda i: baseline[i])
        for pos in range(0, len(ids), 32):
            block = ids[pos : pos + 32]
            replacement[block] = rng.permutation(block)
    return replacement


def fit(rows):
    arms = []
    labels = []
    data = []
    strata = []
    outcomes = []
    mass = []
    for q, w in zip(rows, group_weight(rows), strict=True):
        n = len(q["names"])
        for i, v in enumerate(q["outcomes"]):
            context = arm_context(q, i)
            arms.append(context)
            labels.append([w, v["unassigned"], v["saving"] - context[12]])
            data.extend(join_context(q, i))
            strata.extend(
                [(q["seed"], q["group"], q["period"], i, t) for t in q["kinds"]]
            )
            for name in q["names"]:
                outcomes.append([int(name in v["touch"]), v["credited"].get(name, 0.0)])
                mass.append(w / n)
    x = np.asarray(arms, float)
    w, remaining, residual = np.asarray(labels, float).T
    model = {"other": ridge(x, remaining, w, 0.6), "arm": ridge(x, residual, w, 0.6)}
    x = np.asarray(data, float)
    w = np.asarray(mass)
    y, v = np.asarray(outcomes, float).T
    require(all(v[y == 0] == 0) and sum(y) > 0, "credit without entry")

    def conditional(z, res, weights):
        take = weights > 0
        return ridge(z[take], res[take], weights[take], 0.7)

    model["touch"] = ridge(x, y, w, 0.013, "probability")
    p = expit(evaluate(model["touch"], x))
    model["value"] = conditional(x, v, w * y)
    b = evaluate(model["value"], x)
    shuffle = permute(strata, p)
    for m in (*VARIANTS, "shuffle"):
        k = "directed" if m == "shuffle" else m
        extra = np.vstack([reposition(q["graph"][k], i) for q in rows for i in (0, 1)])
        take = shuffle if m == "shuffle" else np.arange(len(y))
        model[m] = {
            "touch": ridge(extra, (y - p)[take], w, 0.025, offset=p[take]),
            "value": conditional(extra, (v - b)[take], w * y[take]),
        }
    return model


def arm(q, i, model):
    x = np.asarray([arm_context(q, i)])
    n = len(q["names"])
    output = {}
    projections = q["prices"]
    prefix = projections[7 * i : 7 * i + 7]
    unassigned = max(0, float(evaluate(model["other"], x)[0]))
    absolute = max(0, float(evaluate(model["arm"], x)[0]) + x[0, 12])
    base = {"count": sum(item[15] for item in q["joins"][i]), "return": absolute}
    data = np.asarray(join_context(q, i), float).reshape((n, 31))
    logits = evaluate(model["touch"], data)
    conditioned = evaluate(model["value"], data)
    for m in DECOMPOSE:
        if m == "direct":
            u, v = logits, conditioned
        else:
            name = "directed" if m == "quarter" else m
            z = reposition(q["graph"]["directed" if name == "shuffle" else name], i)
            shrink = 0.25 if m == "quarter" else 1.0
            u = logits + shrink * evaluate(model[name]["touch"], z)
            v = conditioned + shrink * evaluate(model[name]["value"], z)
        p = expit(u)
        value = p * np.maximum(0, v)
        output[m] = (p, value)
        base[m] = unassigned + float(value.sum())
    # Physical presence in the starting position or in the projected one.
    for name, col in (("current", 13), ("projected", 15)):
        flags = data[:, col]
        output[name] = (flags, flags)
    return output, base, unassigned, prefix


def forecast(q, model):
    header = {k: q[k] for k in ("group", "case", "period")}
    details = []
    arms = []
    for i in (0, 1):
        estimates, scores, unassigned, prefix = arm(q, i, model)
        arms.append((scores, unassigned, prefix))
        for j, (production, kind) in enumerate(
            zip(q["names"], q["kinds"], strict=True)
        ):
            details.append(
                {
                    **header,
                    "arm": i,
                    "join": production,
                    "kind": kind,
                    **{
                        f"{m}_{k}": float(x[idx][j])
                        for m, x in estimates.items()
                        for idx, k in enumerate(("p", "v"))
                    },
                }
            )
    (left, l, pa), (right, r, pb) = arms
    gap = pa[2] - pb[2]
    greedy = pa[6] - pb[6]
    margins = {
        "price": gap,
        "greedy4": greedy,
        "gains": predict(model["token"], features(q["probes"])) / SCALE,
    }
    decisions = []
    for m in METHODS:
        score = float(margins[m] if m in margins else right[m] - left[m])
        require(np.isfinite(score), "infinite value")
        choice = int((score or gap) > 0)
        decisions.append(
            {
                **header,
                "method": m,
                "first": choice,
                "margin": score,
                "gap": gap,
                "greedy": greedy,
                "chart": q["prices"][-1],
                "left": left.get(m, ""),
                "right": right.get(m, ""),
                "other0": l,
                "other1": r,
            }
        )
    return decisions, details
