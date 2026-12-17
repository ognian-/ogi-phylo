"""Founder-balanced trajectory prediction from physical grammar views and a paired lifted kernel."""

import hashlib

import numpy as np
from frontier_actions import require
from memory_shared import _weights
from preserve_fit import coefficients, contrast, unsigned

SEED = 7719464
OLDSEED = 7719462
STAGES = ("early", "menu")
METHODS = (
    "direct",
    "temporal",
    "spectral",
    "quarter",
    "shuffle",
    "uniform",
    "survival",
    "positive",
    "always",
    "never",
)
TARGETS = ("gain", "survive", "gain4", "gain6", "floor", "work")


def response(old, trial):
    return [
        int(old["job8"]) - int(trial["job8"]),
        int(trial["order"][2:3] == "l"),
        int(old["job4"]) - int(trial["job4"]),
        int(old["job6"]) - int(trial["job6"]),
        int(trial["floor"]) - int(old["floor"]),
        (int(trial["total"]) - int(old["total"])) / 1e6,
    ]


def fit_linear(x, y, w):
    mu = w @ x
    sigma = np.sqrt(w @ ((x - mu) ** 2))
    scale = np.divide(1, sigma, out=np.zeros_like(sigma), where=sigma > 1e-10)
    z = contrast(x, mu, scale, 8)
    base = coefficients(z, y, w, x.shape[1])
    return {"center": mu, "scale": scale, "base": base}


def apply(model, x):
    z = contrast(x, model["center"], model["scale"], 8)
    return z, model["base"][0] + z @ model["base"][1:]


def product(x, y):
    # Sum over distinct feature pairs with no explicit product table.
    return ((x @ y.T) ** 2 - (x * x) @ (y * y).T) * 0.5


def attributes(x, z):
    return unsigned(x, np.clip(z, -6, 6), np.eye(z.shape[1]))


def incidence(attrs, degree):
    return attrs / np.sqrt(np.maximum(1, attrs.sum(1))[:, None] * degree)


def kernels(model, x, z):
    z = np.clip(z, -6, 6)
    d = z.shape[1]
    vertex = incidence(attributes(x, z), model["degree"])
    return vertex @ model["inc"].T, product(z, model["z"]) * (48 / (d * (d - 1)))


def train(rows):
    x = np.asarray([r["temporal"] for r in rows], float)
    simple = np.asarray([r["direct"] for r in rows], float)
    y = np.asarray([r["target"] for r in rows], float)
    groups = np.array([r["case"] for r in rows])
    w, _ = _weights(len(rows), None, groups)
    model = fit_linear(x, y, w)
    model.update({"direct_" + k: v for k, v in fit_linear(simple, y, w).items()})
    z, raw = apply(model, x)
    deviation = y - raw
    replacement = deviation.copy()
    rng = np.random.default_rng(SEED)
    for group in ("base", "multi"):
        ids = [i for i, r in enumerate(rows) if r["group"] == group]
        ids.sort(key=lambda i: (x[i, 0], rows[i]["case"]))
        for offset in range(0, len(ids), 8):
            idx = ids[offset : offset + 8]
            replacement[idx] = deviation[rng.permutation(idx)]
    attrs = attributes(x, z)
    degree = w @ attrs + 1 / len(rows)
    model.update(
        {
            "z": np.clip(z, -6, 6),
            "degree": degree,
            "inc": incidence(attrs, degree),
            "w": w,
        }
    )
    inc, pair = kernels(model, x, z)
    gram = inc + pair
    center = np.eye(len(rows)) - w[None, :]
    root = np.sqrt(w)
    k = (root[:, None] * (center @ gram @ center.T)) * root[None, :]
    eigen, vecs = np.linalg.eigh((k + k.T) * 0.5)
    penalty = max(1e-10, 0.1 * float(k.trace()) / (3 * x.shape[1] + 24))
    inverse = root[:, None] * vecs / np.sqrt(np.maximum(0, eigen) + penalty)
    labels = np.column_stack([deviation, replacement])
    model.update(
        {
            "dual": center.T @ inverse @ inverse.T @ center @ labels,
            "inc_mean": w @ inc,
            "pair_mean": w @ pair,
            "target_mean": w @ labels,
            "eigen": eigen,
            "penalty": np.array(penalty),
        }
    )
    return model


def predict(model, rows):
    simple = np.asarray([r["direct"] for r in rows], float)
    x = np.asarray([r["temporal"] for r in rows], float)
    _, direct = apply(
        {k[7:]: v for k, v in model.items() if k.startswith("direct_")}, simple
    )
    z, temporal = apply(model, x)
    inc, pair = kernels(model, x, z)
    vertex = (inc - model["inc_mean"]) @ model["dual"]
    higher = (pair - model["pair_mean"]) @ model["dual"]
    true, control = np.split(vertex + higher + model["target_mean"], 2, axis=1)
    methods = {
        "direct": direct,
        "temporal": temporal,
        "spectral": temporal + true,
        "quarter": temporal + 0.25 * true,
        "shuffle": temporal + 0.25 * control,
        "incidence": temporal + vertex[:, : len(TARGETS)],
        "interaction": temporal + higher[:, : len(TARGETS)],
    }
    for i, r in enumerate(rows):
        vals = {
            m + "_" + k: float(v[i, j])
            for m, v in methods.items()
            for j, k in enumerate(TARGETS)
        }
        require(all(np.isfinite(v) for v in vals.values()), "unstable prediction")
        yield {k: r[k] for k in ("stage", "group", "case")} | vals


def votes(rows):
    for group in ("base", "multi"):
        subset = [r for r in rows if r["group"] == group]
        require(len(subset) == (64 if group == "base" else 16), "unequal exposure")
        for method in METHODS:

            def value(r, m=method):
                if m == "uniform":
                    return int.from_bytes(
                        hashlib.sha256(
                            f"{SEED}/{r['group']}/{r['case']}".encode()
                        ).digest()[:8],
                        "big",
                    )
                if m == "survival":
                    return r["temporal_survive"]
                if m in ("positive", "always", "never"):
                    return r["temporal_gain"]
                return r[m + "_gain"]

            order = sorted(subset, key=lambda r, key=value: (-key(r), r["case"]))
            for i, r in enumerate(order):
                choice = {"always": True, "never": False, "positive": value(r) > 0}.get(
                    method, i < len(order) // 4
                )
                yield {
                    "group": group,
                    "case": r["case"],
                    "stage": r["stage"],
                    "method": method,
                    "buy": int(choice),
                    "rank": i + 1,
                }
