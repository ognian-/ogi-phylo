"""E0-E2. Score sealed policy and action forecasts on complete matched branches."""

import argparse
import json
from pathlib import Path

import geo_panel as ep
import geo_predict as predict
import numpy as np
import survive_predict as sp
from directed_geometry import check

STAGES = ("action", "arrival", "search1", "search2", "search3", "search4")
# Incremental comparisons. The full forecast includes the same direct price
# and physical data. These are exploratory apart from combined vs direct.
CONTRASTS = [
    ("combined", "direct"),
    ("combined", "cheap_combined"),
    ("combined_tie", "direct"),
    ("opportunity", "margin"),
    ("margin", "conditional"),
    ("conditional", "isotropic"),
    ("isotropic", "volume"),
    ("arrival_only", "direct"),
    ("local", "side"),
    ("shared", "local"),
    ("joint_stars", "independent"),
    ("resolvent", "scalar_resolvent"),
    ("resolvent", "shuffle_resolvent"),
    ("heat", "scalar"),
    ("heat", "shuffle"),
    ("sheaf", "raw"),
    ("residual_2", "residual_0"),
    ("all", "permuted"),
]


def keyed(rows, fields, expected):
    by = {tuple(r[k] for k in fields): r for r in rows}
    check(len(by) == len(rows) and set(by) == set(expected), "unmatched rows")
    return by


def endpoints(rows, cases, early):
    ordered = [(c, a) for c in cases for a in sp.ALL]
    by = keyed(rows, ("case", "candidate_id"), ordered)

    def matrix(key):
        return np.array([int(by[k][key]) for k in ordered], dtype=np.int64).reshape(
            len(cases), -1
        )

    check(
        np.all((matrix("ok") == 1) & (matrix("jobs") == 4) & (matrix("complete") == 1)),
        "incomplete run",
    )
    d = {
        k: matrix(k)
        for k in (*STAGES, "prefix", "literal", "upper", "floor", "gap", "work")
    }
    check(np.all(d["prefix"] == d["prefix"][:, [-1]]), "unmatched prefix")
    check(
        np.array_equal(
            d["prefix"] - d["action"], np.column_stack([early, np.zeros(len(cases))])
        ),
        "price mismatch",
    )
    check(
        np.all(
            (d["upper"] >= d["literal"])
            & (d["floor"] <= d["literal"])
            & (d["upper"] - d["floor"] == d["gap"])
        ),
        "invalid interval",
    )
    return d


def predictions(folder, cases):
    rows = sp.read_rows(folder / "forecast.tsv")
    models = sorted({r["model"] for r in rows})
    by = keyed(
        rows,
        ("case", "model", "candidate_id"),
        ((c, m, a) for c in cases for m in models for a in sp.IDS),
    )

    def matrix(m, key):
        vec = [by[c, m, a][key] for c in cases for a in sp.IDS]
        if all(v == "" for v in vec):
            return None
        a = np.array(vec, dtype=float).reshape(len(cases), sp.H)
        check(np.isfinite(a).all(), "forecast values")
        return a

    return {
        m: {k: matrix(m, k) for k in ("arrival", "search1", "terminal", "loss", "win")}
        for m in models
    }


def decisions(folder, cases, preds, early):
    rows = sp.read_rows(folder / "choices.tsv")
    models = sorted({r["model"] for r in rows})
    by = keyed(rows, ("case", "model"), ((c, m) for c in cases for m in models))
    choices = {
        m: np.array([sp.ALL.index(by[c, m]["candidate_id"]) for c in cases])
        for m in models
    }
    replay = predict.policies(
        {m: np.repeat(p["terminal"][:, :, None], 3, axis=2) for m, p in preds.items()},
        early,
    )
    check(
        set(replay) == set(choices)
        and all(np.array_equal(replay[k], choices[k]) for k in choices),
        "frozen selection",
    )
    return choices


def interval(value, draw, mean=False):
    a = value[draw].sum(1)
    if mean:
        a = a / len(value)
    return [round(float(x), 6) for x in np.quantile(a, [0.025, 0.975])]


def grade(d, chosen, preds, draw):
    n = len(d["literal"])
    g = {k: v[:, [-1]] - v for k, v in d.items()}
    y = g["literal"][:, : sp.H]
    early = g["action"][:, : sp.H]
    mask = early > 0
    i, j = np.triu_indices(sp.H, 1)
    pairs = (early[:, i] == early[:, j]) & (y[:, i] != y[:, j])

    def select(m, k="literal"):
        return g[k][np.arange(n), chosen[m]]

    rows = []
    for m, c in chosen.items():
        score = select(m)
        delta = score - select("direct")
        left, right = interval(delta, draw)
        rows.append(
            {
                "model": m,
                "act": int(sum(c != sp.H)),
                "changed": int(sum(c != chosen["direct"])),
                **{k: int(select(m, k).sum()) for k in STAGES},
                "saved": int(score.sum()),
                "regret": int((g["literal"].max(1) - score).sum()),
                "delta": int(delta.sum()),
                "low": left,
                "high": right,
                "floor_gain": int(-select(m, "floor").sum()),
                "upper_saved": int(select(m, "upper").sum()),
                "gap_reduction": int(select(m, "gap").sum()),
                "work": int((d["work"][:, -1] - select(m, "work")).sum()),
            }
        )
    observations = []
    errors = {}
    for m, p in preds.items():
        pred = p["terminal"]
        errors[m] = np.abs(pred - y).mean(1)
        hits = (
            (1 + np.sign(pred[:, i] - pred[:, j]) * np.sign(y[:, i] - y[:, j]))
            * pairs
            / 2
        ).sum(1)
        brier = (
            ""
            if p["loss"] is None or not mask.any()
            else round(float(np.mean(((p["loss"] - (y < 0)) ** 2)[mask])), 6)
        )
        for k in ("arrival", "search1", "search2", "search3", "literal"):
            z = p[k] if k in ("arrival", "search1") else pred
            truth = g[k][:, : sp.H]
            observations.append(
                {
                    "model": m,
                    "stage": k,
                    "mae": round(float(np.abs(z - truth).mean()), 6),
                    "rmse": round(float(np.sqrt(((z - truth) ** 2).mean())), 6),
                    "predicted_total": round(float(z.sum()), 6),
                    "target_total": int(truth.sum()),
                    "strict_mae": round(float(np.abs(z - truth)[mask].mean()), 6),
                    "flat_mae": round(float(np.abs(z - truth)[~mask].mean()), 6),
                    "reversal_brier": brier if k == "literal" else "",
                    "tie_hits": hits.sum() if k == "literal" else "",
                }
            )
    contrasts = []
    for a, b in CONTRASTS:
        v = select(a) - select(b)
        pair = {
            "challenger": a,
            "base": b,
            "changed": int(sum(chosen[a] != chosen[b])),
            "won": int(sum(v > 0)),
            "lost": int(sum(v < 0)),
            "tied": int(sum(v == 0)),
            "saved": int(v.sum()),
            "low": interval(v, draw)[0],
            "high": interval(v, draw)[1],
            "drop_one_min": int(v.sum() - v.max()),
            "drop_one_max": int(v.sum() - v.min()),
        }
        if a in errors and b in errors:
            e = errors[b] - errors[a]
            pair.update(
                mae_saved=round(float(e.mean()), 6),
                mae_low=interval(e, draw, True)[0],
                mae_high=interval(e, draw, True)[1],
            )
        contrasts.append(pair)
    cohort = {
        "founders": n,
        "holds_total": int(d["literal"][:, -1].sum()),
        "attainable_saved": int(g["literal"].max(1).sum()),
        "potential_founders": int((g["literal"].max(1) > 0).sum()),
        "strict_offers": int(mask.sum()),
        "strict_win": int((mask & (y > 0)).sum()),
        "strict_loss": int((mask & (y < 0)).sum()),
        "flat_win": int((~mask & (y > 0)).sum()),
        "flat_loss": int((~mask & (y < 0)).sum()),
        "discordant": int(pairs.sum()),
        "discordant_founders": int(pairs.any(1).sum()),
        "terminal_vs_search4": int((d["literal"] != d["search4"]).sum()),
        "different_floors": int((np.ptp(d["floor"], axis=1) > 0).sum()),
    }
    return rows, observations, contrasts, cohort


def bins(blocks, folder, d):
    # All thresholds fixed from training values, including repeated zeros.
    # Compare corresponding held outcomes on the same action, preserving ties.
    rows = []
    for block, values in blocks.items():
        module, part = block.split(".")
        names = json.loads((folder / (module + ".json")).read_bytes())["names"][part]
        for j, name in enumerate(names):
            old, fresh = values[:-60, :, j], values[-60:, :, j]
            edges = np.unique(np.quantile(old, [0.2, 0.4, 0.6, 0.8]))
            group = np.searchsorted(edges, fresh, side="left")
            for z in range(len(edges) + 1):
                at = group == z
                if not at.any():
                    continue

                def outcome(k, at=at):
                    return (d[k][:, [-1]] - d[k][:, : sp.H])[at]

                rows.append(
                    {
                        "block": block,
                        "field": name,
                        "bin": z,
                        "n": int(at.sum()),
                        "founders": int(at.any(1).sum()),
                        "mean": round(float(fresh[at].mean()), 6),
                        **{
                            k: round(float(outcome(k).mean()), 6)
                            for k in (*STAGES, "literal")
                        },
                        "strict": int((outcome("action") > 0).sum()),
                        "reversals": int(
                            ((outcome("action") > 0) & (outcome("literal") < 0)).sum()
                        ),
                    }
                )
    return rows


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("run", type=Path)
    parser.add_argument("--verify", action="store_true")
    args = parser.parse_args()
    run = args.run
    folder = predict.verify_lock(run)
    records, blocks = ep.load(run)
    cases = [r["row"]["case"] for r in records if r["role"] == "test"]
    early = blocks["direct.price"][-len(cases) :, :, 0]
    preds = predictions(folder, cases)
    chosen = decisions(folder, cases, preds, early)
    actions = run / "fresh/actions"
    summary = json.loads((actions / "held/SUMMARY.json").read_bytes())
    check(
        summary["errors"] == 0
        and summary["table"] == ep.sha((actions / "held.tsv").read_bytes())
        and summary["choices"] == ep.sha((folder / "choices.tsv").read_bytes()),
        "unsealed action table",
    )
    d = endpoints(sp.read_rows(actions / "held.tsv"), cases, early)
    draw = np.random.default_rng(715).integers(len(cases), size=(4000, len(cases)))
    rows, metrics, contrasts, cohort = grade(d, chosen, preds, draw)
    details = [
        {
            "case": c,
            "model": m,
            "candidate_id": sp.ALL[idx[i]],
            **{
                k: int(d[k][i, -1] - d[k][i, idx[i]])
                for k in (*STAGES, "literal", "gap")
            },
        }
        for i, c in enumerate(cases)
        for m, idx in chosen.items()
    ]
    ep.publish(
        run / "grades",
        {
            "policies.tsv": ep.tsv(rows),
            "forecast.tsv": ep.tsv(metrics),
            "paired.tsv": ep.tsv(contrasts),
            "cohort.json": ep.encode(cohort),
            "features.tsv": ep.tsv(bins(blocks, run / "panel", d)),
            "decisions.tsv": ep.tsv(details),
        },
        args.verify,
    )
    print(cohort, contrasts[0])


if __name__ == "__main__":
    main()
