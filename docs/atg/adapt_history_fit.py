"""Fit forecasts before scoring new donor paths. One transition, one vote."""

import argparse
import json
from pathlib import Path

import numpy as np
from adapt_history import VARIANTS, features, targets
from adapt_history_frames import SEQUENCES, pins
from d1_contacts import ARCHIVE, digest
from flow_natural import Frame, dump
from qualify_joint import require, table

PRIOR = ARCHIVE / "atg-response.ipIBLdJA/history"
SHA = "4efb4d5c45fd1006b71f12cb43a9bdca72ec43055d54f2fd9d9994f336e06872"
TRAIN = {"A": 6, "B": 6, "C": 5, "D": 5}
PENALTY = 0.05
MODELS = ("current", "independent", "discount", *VARIANTS)
PLAN = {
    "train": TRAIN,
    "test": SEQUENCES,
    "penalty": PENALTY,
    "methods": MODELS,
    "primary": "Compare spectral, raw, shuffle and common perturbation on pooled one-arrival marginal Brier loss, marginal MSE, and saved units per two-partner menu with one anchor.",
    "secondary": "Strict saving over either singleton, single offer, excess of two offers over one, transfer to two arrivals and calibrated operator ablations.",
    "tie_rule": "Average uniformly among equal scores after rounding to 9 places. All nominations are made before reading outcomes.",
    "perturbation": "All common roots with discounts 1, 2 and 3. Use the same instantaneous shock on every observed chart.",
    "scope": "Counterfactual optional menus on one alignment. The post-donor chart is exact within each enabled pair. Different anchor menus cannot be added into one saving.",
}


def clips(x):
    v = np.maximum(x, 0.0)
    v[:, 1] = np.minimum(v[:, 1], v[:, 0])
    v[:, 2:] = np.minimum(v[:, 2:], 1.0)
    v[:, 3] = np.minimum(v[:, 3], v[:, 2])
    return v


def rows(x, y):
    # Accumulate uncentered moments so no training matrix is kept across jobs.
    require(len(x) > 0 and len(x) == len(y), "empty training sample")
    return [x.mean(0), y.mean(0), x.T @ x / len(x), x.T @ y / len(y)]


def solve(jobs):
    m, u, a, b = (np.mean(v, axis=0) for v in zip(*jobs, strict=True))
    cov = a - np.outer(m, m)
    spread = np.maximum(0.05, np.sqrt(np.maximum(np.diag(cov), 0)))
    # Penalize standardized slopes and do not penalize the intercept.
    beta = np.linalg.solve(cov + np.diag(PENALTY * spread**2), b - np.outer(m, u))
    return np.vstack((u - m @ beta, beta))


def training():
    require(digest(PRIOR / "SHA256SUMS") == SHA, "prior archive changed")
    hashes = {
        name: h
        for h, name in (
            r.split("  ", 1) for r in (PRIOR / "SHA256SUMS").read_text().splitlines()
        )
    }
    stats = []
    acc = {m: [] for m in VARIANTS}
    pair = {m: [] for m in VARIANTS}
    for path, width in TRAIN.items():
        series = []
        for t in range(width):
            p = Path(f"frames/{path}/{path}{t}.json")
            require(digest(PRIOR / p) == hashes[str(p)], "training frame changed")
            series.append(Frame(json.loads((PRIOR / p).read_text())))
        for t in range(1, width - 1):
            f = features(series[: t + 1])
            y = targets(series[t], series[t + 1], f)
            a, b = f["ix"]
            best = np.maximum(y[a, 0], y[b, 0])
            for name, (u, v) in f["outputs"].items():
                acc[name].append(rows(u, y - f["base"]))
                pair[name].append(rows(v, (best - f["shared"])[:, None]))
            stats.append(
                {
                    "source": series[t].name,
                    "actions": len(y),
                    "pairs": len(a),
                    "useful": int(y[:, 2].sum()),
                    "strict": int(y[:, 3].sum()),
                }
            )
    coeff = {k: solve(v) for k, v in acc.items()}
    coeff.update({k + "_pair": solve(v) for k, v in pair.items()})
    return coeff, stats


def plan():
    return json.loads(
        json.dumps(
            dict(
                PLAN,
                inputs=SHA,
                source={
                    n: digest(Path(__file__).with_name(n))
                    for n in (
                        "adapt_history.py",
                        "adapt_history_frames.py",
                        "adapt_history_fit.py",
                        "adapt_history_grade.py",
                    )
                },
            )
        )
    )


def train(base):
    coeff, stats = training()
    base.mkdir(exist_ok=True, parents=True)
    table(base / "trained.tsv", stats)
    with (base / "coeff.npz").open("xb") as f:
        np.savez(f, **coeff)
    dump(base / "lock.json", dict(plan(), coefficients=digest(base / "coeff.npz")))
    print("locked", digest(base / "lock.json"))


def predict(f, model):
    a, b = f["ix"]
    observed = f["now"]
    actions = {
        "current": np.hstack((observed, observed > 0)),
        "discount": f["base"],
        "independent": f["base"],
    }
    pairs = {
        "current": np.maximum(observed[a, 0], observed[b, 0]),
        "discount": f["shared"],
        "independent": f["independent"],
    }
    for name in VARIANTS:
        x, z = f["outputs"][name]
        d, p = model[name], model[name + "_pair"]
        actions[name] = clips(f["base"] + d[0] + x @ d[1:])
        pred = f["shared"] + p[0, 0] + (z @ p[1:])[:, 0]
        # An alternative pair cannot beat the sum or fall short of its
        # better singleton under the same predictive distribution.
        gain = actions[name][:, 0]
        pairs[name] = np.clip(pred, np.maximum(gain[a], gain[b]), gain[a] + gain[b])
    return np.round(np.stack([actions[m] for m in MODELS]), 9), np.round(
        np.stack([pairs[m] for m in MODELS]), 9
    )


def load(base, path, t):
    frame = base / "frames" / f"{path}{t}.json"
    value = json.loads(frame.read_text())
    require(
        value["inputs"] == pins(SEQUENCES[path][: t + 1])
        and value["name"] == f"{path}{t}",
        "held frame mismatch",
    )
    return Frame(value)


def sign(base, folder):
    lock = json.loads((base / "lock.json").read_text())
    require(
        lock == dict(plan(), coefficients=digest(base / "coeff.npz")), "changed fit"
    )
    with np.load(base / "coeff.npz") as fitted:
        model = dict(fitted)
    folder.mkdir()
    manifest = []
    for path, seq in SEQUENCES.items():
        series = [load(base, path, 0)]
        for t in range(1, len(seq) - 1):
            series.append(load(base, path, t))
            f = features(series)
            require(f is not None, "no eligible offers")
            a, b = predict(f, model)
            dest = folder / f"{path}{t}.npz"
            with dest.open("xb") as sock:
                np.savez(
                    sock,
                    arms=np.array(f["pairs"]),
                    pairs=np.stack(f["ix"]),
                    action=a,
                    package=b,
                )
            manifest.append(
                {
                    "frame": series[-1].name,
                    "source": digest(base / "frames" / f"{path}{t}.json"),
                    "actions": len(f["pairs"]),
                    "pairs": b.shape[1],
                    "sha": digest(dest),
                }
            )
    table(folder / "predictions.tsv", manifest)
    print("predicted", digest(folder / "predictions.tsv"))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("archive", type=Path)
    parser.add_argument("--train", action="store_true")
    parser.add_argument("--out", type=Path)
    args = parser.parse_args()
    if args.train:
        train(args.archive)
    else:
        sign(args.archive, args.out or args.archive / "forecasts")


if __name__ == "__main__":
    main()
