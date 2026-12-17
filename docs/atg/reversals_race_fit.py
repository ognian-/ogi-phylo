"""Estimate terminal forced margin after short physical projection using historical labels only."""

import numpy as np
from frontier_actions import require
from futures_tail_fit import SCALE, features
from futures_tail_grade import predict
from reversals_race_geometry import SEED

OPERATORS = {
    "spectral": "time",
    "single": "single",
    "structure": "structure",
    "pair": "pair",
    "reverse": "reverse",
    "shuffle": "time",
}
STACK = ("gains", "direct", "spectral", "single")


def weight(rows):
    names = [(q["seed"], q["case"]) for q in rows]
    w = np.array([1 / names.count(k) for k in names])
    return w / w.sum()


def design(rows, name):
    x = np.array([r["features"][name] for r in rows])
    return x


def estimate(x, y, w, ridge):
    """Weighted least squares with a separate intercept. Laplacian features already smoothed."""
    center = w @ x
    sigma = np.sqrt(w @ (x - center) ** 2)
    inv = np.divide(1, sigma, out=np.zeros_like(sigma), where=sigma > 1e-8)
    z = np.clip((x - center) * inv, -5, 5)
    mean = w @ z
    z = z - mean
    lhs = z.T @ (w[:, None] * z)
    penalty = ridge * max(1.0, np.trace(lhs) / 64)
    beta = np.linalg.solve(lhs + np.eye(x.shape[1]) * penalty, z.T @ (w * (y - w @ y)))
    return {
        "center": center.tolist(),
        "inv": inv.tolist(),
        "bias": float(w @ y - mean @ beta),
        "beta": beta.tolist(),
    }


def evaluate(model, x):
    return (
        model["bias"]
        + np.clip((x - model["center"]) * model["inv"], -5, 5) @ model["beta"]
    )


def fit(rows):
    w = weight(rows)
    y = np.array([r["target"] - r["greedy"] for r in rows])
    x = design(rows, "counts")
    direct = estimate(x, y, w, 0.6)
    residual = y - evaluate(direct, x)
    placebo = residual.copy()
    rng = np.random.default_rng(SEED)
    for seed, group in sorted({(r["seed"], r["group"]) for r in rows}):
        idx = [
            i for i, r in enumerate(rows) if r["seed"] == seed and r["group"] == group
        ]
        idx.sort(key=lambda i: (rows[i]["gap"], rows[i]["case"]))
        for pos in range(0, len(idx), 8):
            ids = idx[pos : pos + 8]
            placebo[ids] = residual[rng.permutation(ids)]
    return {
        "direct": direct,
        "base": estimate(x[:, :7], y, w, 0.6),
        **{
            name: estimate(
                design(rows, field), placebo if name == "shuffle" else residual, w, 0.5
            )
            for name, field in OPERATORS.items()
        },
    }


def margins(rows, model, token):
    gap = np.array([r["gap"] for r in rows], float)
    greedy = np.array([r["greedy"] for r in rows], float)
    direct = design(rows, "counts")
    price_gains = np.array([predict(token, features(r["pair"])) / SCALE for r in rows])
    counts = greedy + evaluate(model["direct"], direct)
    result = {
        "price": gap,
        "gains": price_gains,
        "greedy4": greedy,
        "linear": greedy + evaluate(model["base"], direct[:, :7]),
        "direct": counts,
    }
    for name, key in OPERATORS.items():
        result[name] = counts + evaluate(model[name], design(rows, key))
    result["quarter"] = counts + 0.25 * (result["spectral"] - counts)
    result["gated"] = np.where(np.abs(gap) >= 2, result["spectral"], greedy)
    return result


def stack_design(results):
    return np.column_stack([results[k] - results["greedy4"] for k in STACK])


def history(rows, token):
    # Train opposite historical cohort for each prediction before learning the stack.
    parts = []
    predictions = []
    for seed in sorted({r["seed"] for r in rows}):
        train = [r for r in rows if r["seed"] != seed]
        test = [r for r in rows if r["seed"] == seed]
        assert len(train) == len(test) == 80
        result = margins(test, fit(train), token)
        parts.append(stack_design(result))
        predictions.extend(
            [
                {
                    "seed": seed,
                    "group": q["group"],
                    "case": q["case"],
                    "target": q["target"],
                    **{k: float(v[i]) for k, v in result.items()},
                }
                for i, q in enumerate(test)
            ]
        )
    require(
        [(r["seed"], r["group"], r["case"]) for r in rows]
        == [(r["seed"], r["group"], r["case"]) for r in predictions],
        "historical pairing",
    )
    y = np.array([r["target"] - r["greedy"] for r in rows])
    return estimate(np.vstack(parts), y, weight(rows), 0.35), predictions


def issue(rows, params):
    m = margins(rows, params["fit"], params["token"])
    m["stack"] = m["greedy4"] + evaluate(params["stack"], stack_design(m))
    for i, r in enumerate(rows):
        prices = r["prices"]
        for name, values in m.items():
            value = float(values[i])
            require(np.isfinite(value), "nonfinite decision")
            choose = int((value if r["complete"] and value != 0 else r["gap"]) > 0)
            yield {
                "group": r["group"],
                "case": r["case"],
                "method": name,
                "after0": prices[0][2],
                "after1": prices[1][2],
                "chart": prices[2][-1],
                "gap": r["gap"],
                "greedy": r["greedy"],
                "complete": r["complete"],
                "margin": value,
                "choose": choose,
            }
