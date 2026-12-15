"""Frozen two-stage comparisons. Fit on complete four-job panels only."""

import argparse
import json
from pathlib import Path

import diverge_donor
import diverge_panel as dp
import flow_predict as fp
import geo_panel as ep
import numpy as np
import survive_predict as sp
from directed_geometry import check
from diverge_panel import TEST, TRAIN, I, J, N
from scipy.special import expit

PLAN = {
    "training": "180 complete four-job historical founders. Hold is a legal action.",
    "cohort": "240 disjoint founders, seed 7719306. Evaluate all submissions.",
    "topology": "E4.1 primary. Lower Brier for probe vs current on all immediate price ties including hold.",
    "decision": "E4.2 primary. Lower four-job regret for spectral_tie vs partners_tie. Both use identical current, probe, history and partner inputs before the spectral addition.",
    "controls": "Secondary contrasts include direct ridge, shuffled partners, ungated effects, raw tied sets and unrestricted selection.",
    "inference": "4000 whole founder bootstrap replicates, seed 703261. Bonferroni 97.5% two-sided intervals for two primary endpoints. Positive gain favors challenger.",
    "rule": "Hold when maximum predicted gain is at most 0.5. Fixed ties keep direct's hold and immediate score stratum. Stable first action on equal forecasts.",
}


def logistic(x, y):
    # L2 penalized likelihood with an unpenalized intercept. Standardize on
    # historical pairs, giving all founders the same total weight.
    z = fp.standardize(x, TRAIN)
    a = np.concatenate((np.ones((*z.shape[:2], 1)), z), -1)
    b = a[:TRAIN].reshape(-1, a.shape[-1])
    target = y.astype(float).ravel()
    coef = np.zeros(b.shape[1])
    penalty = np.full_like(coef, 0.002 * len(b))
    penalty[0] = 0
    for _ in range(24):
        p = expit(b @ coef)
        h = b.T @ ((p * (1 - p))[:, None] * b) + np.diag(penalty)
        change = np.linalg.solve(h, b.T @ (target - p) - penalty * coef)
        coef += change
        if np.max(abs(change)) < 1e-8:
            break
    return expit(a[TRAIN:] @ coef)


def difference(z):
    return z[:, I] - z[:, J]


def symmetric(z):
    return np.concatenate((np.abs(difference(z)), (z[:, I] + z[:, J]) / 2), -1)


def paired_ridge(x, y, mask):
    # Equivalent to adding each reversed pair with opposite target. This
    # keeps the fitted map odd without fitting an intercept.
    train = x[:TRAIN][mask]
    s = np.sqrt(np.mean(train * train, axis=0))
    scale = np.divide(1, s, out=np.zeros_like(s), where=s > 1e-9)
    z = train * scale
    w = np.linalg.solve(z.T @ z + (0.3 * len(z)) * np.eye(z.shape[1]), z.T @ y[mask])
    return (x[TRAIN:] * scale) @ w


def potential(v):
    # For p_ij = value(i)-value(j), sum over j and subtract hold.
    incidence = np.eye(N)[I] - np.eye(N)[J]
    values = v @ incidence / N
    return values - values[:, [-1]]


def fit(a, labels):
    flags = labels["topology"]
    truth = -difference(labels["literal"])
    current = np.concatenate((a["instant"], a["current"]), -1)
    probed = np.concatenate((current, a["probe"]), -1)
    past = np.concatenate((probed, a["history"]), -1)
    raw = np.concatenate((past, a["raw_distance"], symmetric(a["partners"])), axis=-1)
    base = a["direct"]
    ctl = symmetric(base)
    joint = np.concatenate((base, a["partners"]), -1)
    banks = {
        "current": (current, base),
        "probe": (probed, base),
        "history": (past, base),
        "partners": (raw, joint),
        "spectral": (
            np.concatenate((raw, a["distance"], symmetric(a["spectral"])), -1),
            np.concatenate((joint, a["spectral"]), -1),
        ),
        "shuffle": (
            np.concatenate((raw, a["shuffle_distance"], symmetric(a["shuffle"])), -1),
            np.concatenate((joint, a["shuffle"]), -1),
        ),
    }
    prob = {"instant": a["instant"][TRAIN:, :, 0], "direct": logistic(ctl, flags)}
    for k in (
        "disjoint",
        "possible",
        "race",
        "sticky_race",
        "independent",
        "soft",
        "price_change",
    ):
        prob[k] = a["probe"][TRAIN:, :, diverge_donor.NAMES["probe"].index(k)]
    if "exact" in a:
        prob["exact"] = a["exact"][TRAIN:, :, 0]
    cond = {}
    pairs = {}
    for k, (features, actions) in banks.items():
        prob[k] = logistic(np.concatenate((ctl, features), -1), flags)
        diff = difference(actions)
        # Shared signed features interact with local price, topology and
        # conditional spread. No future branch indicator is available here.
        x = np.concatenate(
            (
                diff,
                diff * a["instant"][:, :, [0]],
                diff * a["probe"][:, :, [diverge_donor.NAMES["probe"].index("race")]],
            ),
            -1,
        )
        if k == "current":
            x = diff
        cond[k] = paired_ridge(x, truth, flags)
        pairs[k] = prob[k] * cond[k]
        pairs["ungated_" + k] = paired_ridge(x, truth, np.ones_like(flags, bool))
    for k in ("partners", "spectral", "shuffle"):
        pairs["exact_" + k] = prob["exact"] * cond[k]
    for k in ("race", "sticky_race", "instant", "exact"):
        if k in prob:
            pairs[k] = prob[k] * cond["probe"]
    # Independent action ridge, with the same four-job target and features
    # used by this study's strong direct policy.
    y = (labels["literal"][:, [-1]] - labels["literal"][:, : sp.H])[:, :, None]
    d = base[:, : sp.H, :-1]
    direct = fp.forecast(d, d[:, :, :0], y, 0)[:, :, 0]
    pairs["direct"] = difference(np.column_stack((direct, np.zeros(len(direct)))))
    for group in (pairs, cond, prob):
        for v in group.values():
            check(
                v.shape == (TEST, len(I)) and np.isfinite(v).all(), "invalid comparison"
            )
    check(
        all(np.all((v >= -1e-8) & (v <= 1 + 1e-8)) for v in prob.values()),
        "probability",
    )
    return prob, cond, pairs


def policies(pairs, early):
    chosen = {}
    margins = {k: potential(v)[:, : sp.H] for k, v in pairs.items()}
    for k, v in margins.items():
        chosen[k] = fp.choose(v)
    for k, v in margins.items():
        if k != "direct":
            chosen[k + "_tie"] = fp.tie(chosen["direct"], early, v)
    chosen["hold"] = np.full(len(early), sp.H)
    chosen["greedy"] = early.argmax(1)
    return chosen


def decisions(records, chosen):
    return ep.tsv(
        [
            {"case": r["case"], "model": k, "candidate_id": sp.ALL[v[i]]}
            for i, r in enumerate(records[TRAIN:])
            for k, v in chosen.items()
        ]
    )


def seal(q, verify):
    records, a, labels = dp.load(q)
    p, c, v = fit(a, labels)
    chosen = policies(v, a["direct"][TRAIN:, : sp.H, 0])
    files = {
        "choices.tsv": decisions(records, chosen),
        "prob.npz": fp.binary(**p),
        "conditional.npz": fp.binary(**c),
        "pairs.npz": fp.binary(**v),
    }
    plan = {
        "plan": PLAN,
        "choices_sha256": ep.sha(files["choices.tsv"]),
        "actions": list(sp.ALL),
        "source": ep.pins(
            ep.SOURCE, ["diverge_predict.py", "flow_predict.py", "temporal_operator.py"]
        ),
        "panel": ep.pins(q, ["panel/manifest.json"]),
        "files": {k: ep.sha(v) for k, v in files.items()},
    }
    files["freeze.json"] = ep.encode(plan)
    ep.publish(q / "fresh/predict", files, verify)
    print(len(chosen), "policies", len(p), "probabilities", plan["choices_sha256"])


def load(q):
    folder = q / "fresh/predict"
    info = json.loads((folder / "freeze.json").read_bytes())
    ep.require_pins(folder, info["files"])
    ep.require_pins(q, info["panel"])
    ep.require_pins(ep.SOURCE, info["source"])
    check(info["plan"] == PLAN and info["actions"] == list(sp.ALL), "plan")
    records, a, _ = dp.load(q)

    def read(k):
        with np.load(folder / (k + ".npz"), allow_pickle=False) as data:
            return dict(data)

    pairs = read("pairs")
    early = a["direct"][TRAIN:, :, 0]
    chosen = policies(pairs, early[:, : sp.H])
    check(
        ep.sha(decisions(records, chosen)) == info["choices_sha256"], "mismatched picks"
    )
    return records[TRAIN:], early, read("prob"), read("conditional"), pairs, chosen


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("q", type=Path)
    cli.add_argument("--verify", action="store_true")
    args = cli.parse_args()
    seal(args.q, args.verify)
