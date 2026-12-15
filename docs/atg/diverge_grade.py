"""E4.1 and E4.2. Paired grading after the forecast lock and branch replay."""

import argparse
import json
from pathlib import Path

import diverge_panel as dp
import diverge_predict as fit
import geo_grade
import geo_panel as ep
import numpy as np
import survive_predict as sp
from directed_geometry import check
from diverge_panel import I, J, N
from scipy.stats import rankdata

SEED = 703261
REPS = 4000
TIMING = (
    "work",
    "proof_work",
    "verify_work",
    "search_work",
    "search_session",
    "solve_cpu",
    "check_cpu",
    "wall_ns",
)


def bootstrap(n):
    draws = np.random.default_rng(SEED).integers(n, size=(REPS, n))
    return np.array([np.bincount(v, minlength=n) for v in draws], float)


def comparison(gain, weights, counts=None):
    """Founder totals for selection, ratio of pooled losses for predictions."""
    gain = np.asarray(gain, float)
    sample = weights @ gain
    value = gain.sum()
    if counts is not None:
        denom = weights @ counts
        check(counts.sum() > 0, "empty stratum")
        sample = sample[denom > 0] / denom[denom > 0]
        value /= counts.sum()
    lo, hi = np.quantile(sample, [0.0125, 0.9875])
    return {
        "gain": float(value),
        "lo": float(lo),
        "hi": float(hi),
        "replicates": len(sample),
    }


def auc(y, p):
    pos = int(y.sum())
    neg = len(y) - pos
    if not pos or not neg:
        return None
    return float((rankdata(p)[y].sum() - pos * (pos + 1) / 2) / (pos * neg))


def reliability(y, p):
    """Fixed tenths with 1 included in the last bin."""
    bins = np.minimum(9, np.maximum(0, (10 * p).astype(int)))
    result = []
    for b in np.unique(bins):
        selected = bins == b
        result.append(
            {
                "decile": int(b),
                "n": int(selected.sum()),
                "prediction": float(p[selected].mean()),
                "observed": float(y[selected].mean()),
            }
        )
    return result


def topology_metrics(probs, truth, masks, weights):
    rows = []
    calibration = []
    contrasts = []
    losses = {k: (p - truth) ** 2 for k, p in probs.items()}
    for label, mask in masks.items():
        counts = mask.sum(1)
        if not counts.any():
            continue
        obs = truth[mask]
        for name, p in probs.items():
            check(
                np.isfinite(p).all() and p.min() >= -1e-8 and p.max() <= 1 + 1e-8,
                "probability",
            )
            v = p[mask]
            bins = reliability(obs, v)
            calibration.extend({"stratum": label, "model": name, **r} for r in bins)
            loss = (losses[name] * mask).sum(1)
            rows.append(
                {
                    "stratum": label,
                    "model": name,
                    "pairs": len(obs),
                    "founders": int((counts > 0).sum()),
                    "positive": int(obs.sum()),
                    "actual": obs.mean(),
                    "prediction": v.mean(),
                    "brier": loss.sum() / len(v),
                    "founder_brier": np.mean(loss[counts > 0] / counts[counts > 0]),
                    "auc": auc(obs, v),
                    "accuracy": np.mean((v >= 0.5) == obs),
                    "ece": sum(
                        r["n"] * abs(r["observed"] - r["prediction"]) for r in bins
                    )
                    / len(obs),
                }
            )
        for a, b in controls(probs):
            diff = ((losses[b] - losses[a]) * mask).sum(1)
            contrasts.append(
                {
                    "stratum": label,
                    "challenger": a,
                    "base": b,
                    **comparison(diff, weights, counts),
                }
            )
    return rows, calibration, contrasts


def controls(group):
    pairs = [(k, "current") for k in group if k != "current"]
    pairs.extend(
        (a, b)
        for a, b in [
            ("probe", "direct"),
            ("probe", "instant"),
            ("probe", "exact"),
            ("partners", "history"),
            ("spectral", "partners"),
            ("spectral", "shuffle"),
            ("exact_spectral", "exact_partners"),
            ("exact_spectral", "exact_shuffle"),
            ("spectral", "ungated_spectral"),
            ("partners", "ungated_partners"),
            ("probe", "ungated_probe"),
            ("exact", "probe"),
            ("probe", "race"),
        ]
        if a in group and b in group
    )
    return pairs


def effect_metrics(cond, pairs, truth, discordance, masks, weights):
    rows = []
    contrasts = []
    for kind, forecasts in (("conditional", cond), ("marginal", pairs)):
        for label in ("all", "ties", "different_price", "ties_no_hold", "ties_hold"):
            mask = masks[label]
            if kind == "conditional":
                mask = mask & discordance
            n = mask.sum(1)
            if not n.any():
                continue
            y = truth[mask]
            errors = {}
            for name, p in forecasts.items():
                v = p[mask]
                e = v - y
                strict = y != 0
                errors[name] = (abs(p - truth) * mask).sum(1)
                rows.append(
                    {
                        "stage": kind,
                        "stratum": label,
                        "model": name,
                        "pairs": len(y),
                        "founders": int((n > 0).sum()),
                        "strict": int(strict.sum()),
                        "mae": abs(e).mean(),
                        "rmse": np.sqrt((e**2).mean()),
                        "mean_pred": v.mean(),
                        "mean_observed": y.mean(),
                        "abs_pred": abs(v).mean(),
                        "abs_observed": abs(y).mean(),
                        "direction": (
                            1 + np.sign(v[strict]) * np.sign(y[strict])
                        ).mean()
                        / 2
                        if strict.any()
                        else None,
                    }
                )
            for a, b in controls(forecasts):
                contrasts.append(
                    {
                        "stage": kind,
                        "stratum": label,
                        "challenger": a,
                        "base": b,
                        **comparison(errors[b] - errors[a], weights, n),
                    }
                )
    return rows, contrasts


def options(chosen, early, d):
    result = dict(chosen)
    base = result["direct"]
    idx = np.arange(len(base))
    target = early[idx, base]
    frozen = early == target[:, None]
    frozen[:, -1] = base == sp.H
    frozen[base == sp.H, : sp.H] = False
    for name, p in chosen.items():
        check(p.shape == base.shape and np.all((0 <= p) & (p < N)), "invalid action")
        if name.endswith("_tie"):
            check(frozen[idx, p].all(), "stratum broken")
    # Prefer holding in a terminal tie, then the original menu order.
    best = d["literal"].min(1)
    result["oracle"] = np.where(
        d["literal"][:, -1] == best, sp.H, d["literal"].argmin(1)
    )
    result["oracle_tie"] = np.where(frozen, d["literal"], np.inf).argmin(1)
    return result


def decision_metrics(chosen, early, d, records, weights):
    n = len(early)
    idx = np.arange(n)
    actions = options(chosen, early, d)
    selected = {k: d["literal"][idx, v] for k, v in actions.items()}
    rows = []
    details = []
    contrasts = []
    runtime = []
    for k, v in actions.items():
        score = selected[k]
        versus = selected["direct"] - score
        saving = selected["hold"] - score
        gap = d["upper"][idx, v] - d["floor"][idx, v]
        rows.append(
            {
                "model": k,
                "active": int(sum(v != sp.H)),
                "changed": int(sum(v != actions["direct"])),
                **{name: int(d[name][idx, v].sum()) for name in dp.STAGES},
                "literal": int(score.sum()),
                "saved": int(saving.sum()),
                "regret": int((score - selected["oracle"]).sum()),
                "vs_direct": int(versus.sum()),
                "wins": int(sum(versus > 0)),
                "losses": int(sum(versus < 0)),
                "floor": int(d["floor"][idx, v].sum()),
                "gap": int(gap.sum()),
            }
        )
        runtime.append({"model": k, **{name: d[name][idx, v].sum() for name in TIMING}})
        for i in idx:
            details.append(
                {
                    "uid": records[i]["uid"],
                    "model": k,
                    "candidate_id": sp.ALL[v[i]],
                    "price": d["action"][i, v[i]],
                    "literal": score[i],
                    "saved": saving[i],
                    "regret": score[i] - selected["oracle"][i],
                    "work": d["work"][i, v[i]],
                }
            )
    pairs = [(k, "direct") for k in actions if k != "direct"]
    pairs.extend(
        (a, b)
        for a, b in [
            ("spectral", "partners"),
            ("spectral", "shuffle"),
            ("partners", "history"),
            ("spectral", "ungated_spectral"),
            ("partners", "ungated_partners"),
            ("exact_spectral", "exact_partners"),
            ("exact_spectral", "spectral"),
            ("exact_partners", "partners"),
            ("probe", "current"),
            ("probe", "ungated_probe"),
        ]
        for a, b in ((a, b), (a + "_tie", b + "_tie"))
        if a in actions and b in actions
    )
    for a, b in pairs:
        g = selected[b] - selected[a]
        contrasts.append(
            {
                "challenger": a,
                "base": b,
                "changed": int(sum(actions[a] != actions[b])),
                "won": int(sum(g > 0)),
                "lost": int(sum(g < 0)),
                "tied": int(sum(g == 0)),
                "omit_min": int(g.sum() - g.max()),
                "omit_max": int(g.sum() - g.min()),
                **comparison(g, weights),
            }
        )
    return rows, details, contrasts, runtime


def bind(q, records):
    """Require the actual replayed branch table and frozen choice pins."""
    folder = q / "fresh"
    labels = q / "labels"
    summary = json.loads((folder / "actions/held/SUMMARY.json").read_bytes())
    frozen = json.loads((folder / "predict/freeze.json").read_bytes())
    meta = json.loads((labels / "test.json").read_bytes())
    check(
        summary["founders"] == len(records)
        and summary["errors"] == 0
        and summary["rows"] == len(records) * N == meta["rows"]
        and meta["tables"] == {str(dp.SEED): summary}
        and summary["choices"]
        == ep.sha((folder / "predict/choices.tsv").read_bytes())
        == frozen["choices_sha256"]
        and summary["table"] == ep.sha((folder / "actions/held.tsv").read_bytes())
        and summary["plan"] == ep.sha((folder / "actions/held/PLAN.json").read_bytes())
        and summary["search"] == ep.sha((folder / "actions/search.tsv").read_bytes())
        and meta["sha256"] == ep.sha((labels / "test.tsv").read_bytes()),
        "unbound actions",
    )
    return summary


def attach_runtime(q, records, d):
    keys = [(r["case"], a) for r in records for a in sp.ALL]
    folder = q / "fresh/actions"
    for src, fields in (
        (
            "held.tsv",
            (
                *dp.STAGES,
                "literal",
                "upper",
                "floor",
                "work",
                "proof_work",
                "verify_work",
                "solve_cpu",
                "check_cpu",
                "wall_ns",
            ),
        ),
        ("search.tsv", ("search_work", "search_session")),
    ):
        rows = geo_grade.keyed(
            sp.read_rows(folder / src), ("case", "candidate_id"), keys
        )
        for k in fields:
            z = np.array(
                [rows[key][k] for key in keys], float if k.endswith("_cpu") else int
            ).reshape(len(records), N)
            if k in d:
                check(np.array_equal(z, d[k]), "changed endpoint")
            else:
                d[k] = z


def grade(records, early, prob, cond, pairs, chosen, d):
    ties = early[:, I] == early[:, J]
    hold = np.broadcast_to(J == sp.H, ties.shape)
    actual = d["topology"]
    prior = d["action_topology"]
    check(np.array_equal(prob["instant"], prior), "prefix topology mismatch")
    check(np.array_equal(d["literal"], d["search4"]), "different search endpoint")
    masks = {
        "all": np.ones_like(ties),
        "ties": ties,
        "different_price": ~ties,
        "ties_no_hold": ties & ~hold,
        "ties_hold": ties & hold,
        "ties_pre_equal": ties & ~prior,
        "ties_pre_different": ties & prior,
    }
    weights = bootstrap(len(early))
    predictions, bins, brier = topology_metrics(prob, actual, masks, weights)
    truth = d["literal"][:, J] - d["literal"][:, I]
    effects, comparisons = effect_metrics(cond, pairs, truth, actual, masks, weights)
    policies, decisions, paired, times = decision_metrics(
        chosen, early, d, records, weights
    )
    primary = {
        "founders": len(records),
        "pairs": ties.size,
        "price_ties": int(ties.sum()),
        "arrival_divergent": int(actual.sum()),
        "price_ties_divergent": int((actual & ties).sum()),
        "same_topology_nonzero_effect": int((~actual & (truth != 0)).sum()),
        "same_topology": int((~actual).sum()),
        "unequal_floors": int((np.ptp(d["floor"], axis=1) > 0).sum()),
        "topology": next(
            r
            for r in brier
            if r["stratum"] == "ties"
            and r["challenger"] == "probe"
            and r["base"] == "current"
        ),
        "decision": next(
            r
            for r in paired
            if r["challenger"] == "spectral_tie" and r["base"] == "partners_tie"
        ),
    }
    tables = {
        "probability": predictions,
        "calibration": bins,
        "brier_pairs": brier,
        "effects": effects,
        "effect_pairs": comparisons,
        "policies": policies,
        "paired": paired,
        "decisions": decisions,
        "runtime": times,
    }
    return primary, tables


def run(q, verify):
    inputs = fit.load(q)
    records, early = inputs[:2]
    bind(q, records)
    d = dp.labels(q, "test", records, early)
    attach_runtime(q, records, d)
    primary, tables = grade(*inputs, d)
    files = {k + ".tsv": ep.tsv(v) for k, v in tables.items()}
    files["primary.json"] = ep.encode(primary)
    files["manifest.json"] = ep.encode(
        {
            "plan": fit.PLAN,
            "seed": SEED,
            "reps": REPS,
            "inputs": ep.pins(
                q,
                [
                    "fresh/predict/freeze.json",
                    "fresh/actions/held/SUMMARY.json",
                    "labels/test.json",
                ],
            ),
            "script": ep.sha(Path(__file__).read_bytes()),
            "files": {k: ep.sha(v) for k, v in files.items()},
        }
    )
    ep.publish(q / "grades", files, verify)
    print(primary)


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("archive", type=Path)
    cli.add_argument("--verify", action="store_true")
    args = cli.parse_args()
    run(args.archive, args.verify)
