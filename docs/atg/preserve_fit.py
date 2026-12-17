"""Fit opening and retention once. Replay all locked forecasts and decisions from coefficients."""

import argparse
import json
from pathlib import Path
from time import process_time_ns

import numpy as np
from frontier_actions import digest, require, table
from memory_shared import SEED as FOLD_SEED, _weights
from preserve_race_model import MODELS, SEED, decide, domains, examples, requests
from response_schedule import save
from survive_predict import read_rows


def contrast(raw, center, scale, limit):
    z = (raw - center) * scale
    return np.clip(z, -limit, limit)


def unsigned(raw, z, fold):
    return np.column_stack(
        [
            a @ fold
            for a in (np.maximum(z, 0), np.maximum(-z, 0), (raw == 0).astype(float))
        ]
    )


def coefficients(x, y, w, width):
    """Weighted ridge with the unpenalized intercept absorbed into its own row."""
    center = w @ x
    target = w @ y
    mat = x - center
    gram = mat.T @ (w[:, None] * mat)
    penalty = max(1e-10, 0.1 * gram.trace() / width)
    cov = mat.T @ (w[:, None] * (y - target))
    coef = np.linalg.solve(gram + penalty * np.eye(len(gram)), cov)
    return np.vstack([target - center @ coef, coef])


def fit(rows):
    x = np.array([r["x"] for r in rows], dtype=float)
    y = np.array([r["y"] for r in rows], dtype=float)
    n, d = x.shape
    groups = np.array([r["case"] for r in rows])
    w, _ = _weights(n, None, groups)
    center = w @ x
    std = np.sqrt(w @ ((x - center) ** 2))
    scale = np.divide(1, std, out=np.zeros_like(std), where=std > 1e-10)
    linear = contrast(x, center, scale, 8)
    base = coefficients(linear, y, w, d)
    residual = y - (base[0] + linear @ base[1:])
    placebo = residual.copy()
    rng = np.random.default_rng(SEED)
    for group in np.unique(groups):
        idx = np.flatnonzero(groups == group)
        placebo[idx] = residual[rng.permutation(idx)]
    z = contrast(x, center, scale, 6)
    fold = (
        np.eye(24)[np.random.default_rng(FOLD_SEED).integers(0, 24, d)]
        if d > 24
        else np.eye(d)
    )
    channels = unsigned(x, z, fold)
    degree = w @ channels + 1 / n
    incidence = channels / np.sqrt(np.maximum(1, channels.sum(1))[:, None] * degree)
    i, j = np.triu_indices(d, 1)
    factor = np.sqrt(48 / (d * (d - 1)))
    terms = np.column_stack([incidence, z[:, i] * z[:, j] * factor])
    corr = coefficients(
        terms, np.column_stack([residual, placebo]), w, incidence.shape[1] + 24
    )
    # Fold all off-diagonal coefficients into triangular quadratic forms.
    k = incidence.shape[1] + 1
    quadratic = np.zeros((d, d, corr.shape[1]))
    quadratic[i, j] = factor * corr[k:]
    return {
        "center": center,
        "scale": scale,
        "base": base,
        "fold": fold,
        "degree": degree,
        "incidence": corr[:k],
        "quadratic": quadratic,
    }


def evaluate(model, raw):
    x = np.asarray(raw, dtype=float)
    require(
        x.ndim == 2 and x.shape[1] == len(model["center"]) and np.all(np.isfinite(x)),
        "invalid predictors",
    )
    z = contrast(x, model["center"], model["scale"], 8)
    direct = model["base"][0] + z @ model["base"][1:]
    z = np.clip(z, -6, 6)
    a = unsigned(x, z, model["fold"])
    inc = a / np.sqrt(np.maximum(1, a.sum(1))[:, None] * model["degree"])
    delta = (
        model["incidence"][0]
        + inc @ model["incidence"][1:]
        + np.einsum("ni,nj,ijk->nk", z, z, model["quadratic"])
    )
    return {
        "linear": direct,
        "residual": direct + delta[:, :3],
        "shuffle": direct + delta[:, 3:],
    }


def train(old):
    rows = examples(old)
    return {
        action: fit([r for r in rows if r["action"] == action])
        for action in ("open", "retain")
    }


def load(path):
    with np.load(path, allow_pickle=False) as data:
        return {
            key: {k.split("/", 1)[1]: data[k] for k in data if k.startswith(key + "/")}
            for key in ("open", "retain")
        }


def predict(models, items):
    """Equivalent to the registered apply() interface, without fitting at decision time."""
    for action, model in models.items():
        subset = [r for r in items if r["action"] == action]
        if not subset:
            continue
        estimates = evaluate(model, [r["x"] for r in subset])
        for method in MODELS:
            for r, (gain, clock, chance) in zip(subset, estimates[method], strict=True):
                work = float(1e6 * np.expm1(np.clip(clock, 0, 9)))
                p = float(np.clip(chance, 0, 1))
                yield {
                    **{k: v for k, v in r.items() if k != "x"},
                    "method": method,
                    "gain": float(gain),
                    "work": work,
                    "p": p,
                    "buy": int(gain > 0 and p >= 0.5 and work <= r["room"]),
                }


def quote(models, case, observations, bootstrap, cap):
    """Caller supplies only the prefix features already observed for this founder."""
    return list(predict(models, list(requests(case, observations, bootstrap, cap))))


def run(t, check):
    root = t / "fit"
    root.mkdir(exist_ok=True)
    file = root / "coefficients.npz"
    begin = process_time_ns()
    full = train(t.parent / "atg-bundles.I7Sm4FPE")
    fit_time = process_time_ns() - begin
    if not check and not file.exists():
        np.savez(
            file, **{a + "/" + k: v for a, d in full.items() for k, v in d.items()}
        )
    models = load(file)
    for a, d in full.items():
        for k, v in d.items():
            np.testing.assert_allclose(models[a][k], v, atol=2e-10, rtol=1e-10)
    rows = {
        (r["case"], r["arm"]): {
            k: json.loads(v) for k, v in r.items() if k not in ("case", "arm")
        }
        for r in read_rows(t / "race/features.tsv")
    }
    queries = list(domains(rows))
    start = process_time_ns()
    outputs = [f for r in queries for f in predict(models, [r])]
    elapsed = process_time_ns() - start

    def key(r):
        return (
            r["case"],
            r["action"],
            r["arm"],
            int(r["cap"]),
            int(r["depth"]),
            r["method"],
        )

    frozen = {key(r): r for r in read_rows(t / "race/forecasts.tsv")}
    require(
        len(outputs) == len(frozen) == len(set(map(key, outputs))), "forecast coverage"
    )
    maximum = np.zeros(3)
    for r in outputs:
        f = frozen[key(r)]
        vals = lambda record: np.array(
            [float(record[k]) for k in ("gain", "work", "p")]
        )
        maximum = np.maximum(maximum, np.abs(vals(r) - vals(f)))
        np.testing.assert_allclose(vals(r), vals(f), rtol=1e-9, atol=1e-7)
        require(int(f["buy"]) == r["buy"], "changed purchase")
    result = list(decide(rows, outputs))
    frozen_choices = read_rows(t / "race/decisions.tsv")
    require(
        [{k: str(v) for k, v in r.items()} for r in result] == frozen_choices,
        "changed schedule",
    )
    table(
        root / "decisions.tsv", result, check=check or (root / "decisions.tsv").exists()
    )
    proof = {
        "queries": len(queries),
        "predictions": len(outputs),
        "schedules": len(result),
        "max_error": maximum.tolist(),
        "model": digest(file),
        "decisions": digest(root / "decisions.tsv"),
    }
    save(root / "audit.json", proof, check)
    print(proof, flush=True)
    if not check:
        save(
            root / "cost.json",
            {
                "fit_ns": fit_time,
                "one_at_a_time_ns": elapsed,
                "bytes": file.stat().st_size,
            },
            False,
        )


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("study", type=Path)
    cli.add_argument("--check", action="store_true")
    args = cli.parse_args()
    run(args.study.resolve(), args.check)
