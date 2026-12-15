"""Grade locked E3 policy contrasts and E4 action-level forecasts."""

import argparse
import json
from pathlib import Path

import flow_grid
import flow_lock
import flow_predict as fp
import geo_grade as eg
import geo_panel as ep
import geometry_design as design
import numpy as np
import survive_predict as sp
from directed_geometry import check

STAGES = (*eg.STAGES[1:], "literal")


def rounded(x):
    return round(float(x), 7)


def estimate(x, draw):
    return eg.interval(x, draw)


def cohort(run):
    _, info, early, pred, choices, ctrl, grid = flow_lock.load(run)
    base = run / "fresh"
    path = base / "actions/held.tsv"
    seal = json.loads((base / "actions/held/SUMMARY.json").read_bytes())
    check(
        seal["choices"] == info["choices_sha256"]
        and seal["table"] == ep.sha(path.read_bytes())
        and seal["errors"] == 0,
        "branch receipt",
    )
    for f in ("freeze.json", "choices.tsv"):
        check(
            (base / "predict" / f).read_bytes()
            == (base / "actions/held" / f).read_bytes(),
            "unmatched seal",
        )
    d = eg.endpoints(sp.read_rows(path), info["cases"], early)
    g = {k: v[:, [-1]] - v for k, v in d.items()}
    return info["cases"], early, pred, choices, ctrl, grid, d, g


def report_policies(choices, g, d):
    n = len(g["literal"])
    draw = np.random.default_rng(91281).integers(n, size=(4000, n))
    idx = np.arange(n)
    base = choices["direct"]
    scores = g["literal"]
    results = []
    for name, c in choices.items():
        score = scores[idx, c]
        v = score - scores[idx, base]
        low, high = estimate(v, draw)
        results.append(
            {
                "model": name,
                "act": int(sum(c != sp.H)),
                "changed": int(sum(c != base)),
                **{k: int(g[k][idx, c].sum()) for k in (*eg.STAGES, "literal")},
                "regret": int((scores.max(1) - score).sum()),
                "delta": int(v.sum()),
                "wins": int(sum(v > 0)),
                "losses": int(sum(v < 0)),
                "low": low,
                "high": high,
                "drop_min": int(v.sum() - v.max()),
                "drop_max": int(v.sum() - v.min()),
                "floor_gain": int(-g["floor"][idx, c].sum()),
                "upper_saved": int(g["upper"][idx, c].sum()),
                "gap_reduction": int(g["gap"][idx, c].sum()),
                "native_work": int(d["work"][idx, c].sum()),
            }
        )
    return results


def calibration(z, truth):
    center = z - z.mean()
    slope = (center * truth).sum() / (center**2).sum() if np.any(center) else 0
    return rounded(slope)


def accuracy(early, z, truth, baseline):
    flat = early == 0
    i, j = np.triu_indices(sp.H, 1)
    pairs = early[:, i] == early[:, j]
    p = (z[:, i] - z[:, j])[pairs]
    y = (truth[:, i] - truth[:, j])[pairs]
    hits = (np.sign(y) * np.sign(p) + 1) / 2
    abs_err = np.abs(z - truth)
    return {
        "mae": rounded(abs_err.mean()),
        "rmse": rounded(np.sqrt(np.mean(abs_err**2))),
        "flat_mae": rounded(abs_err[flat].mean()),
        "strict_mae": rounded(abs_err[~flat].mean()),
        "bias": rounded((z - truth).mean()),
        "slope": calibration(z, truth),
        "tie_mae": rounded(np.mean(abs(p - y))),
        "discordant": int((y != 0).sum()),
        "hits": float(hits[y != 0].sum()),
        "rescues": int(((truth > 0) & (baseline <= 0) & (z > 0)).sum()),
        "new_false_wins": int(((truth <= 0) & (baseline <= 0) & (z > 0)).sum()),
    }


def diagnostics(early, pred, chosen, g, d):
    base = chosen["direct"]
    n = len(early)
    y = g["literal"][:, : sp.H]
    i, j = np.triu_indices(sp.H, 1)
    ties = early[:, i] == early[:, j]
    discord = ties & (y[:, i] != y[:, j])
    allowed = (early == g["action"][np.arange(n), base, None]) & (base != sp.H)[:, None]
    restricted = np.where(allowed, y, -np.inf).max(1)
    direct = g["literal"][np.arange(n), base]
    potential = np.where(base == sp.H, 0, restricted) - direct
    check((potential >= 0).all(), "negative oracle gain")
    data = {
        "founders": n,
        "offers": int(y.size),
        "holds_total": int(d["literal"][:, -1].sum()),
        "strict": int((early > 0).sum()),
        "reversals": int(((early > 0) & (y < 0)).sum()),
        "flat_win": int(((early == 0) & (y > 0)).sum()),
        "flat_loss": int(((early == 0) & (y < 0)).sum()),
        "different_floors": int((np.ptp(d["floor"], axis=1) > 0).sum()),
        "terminal_vs_search4": int((d["literal"] != d["search4"]).sum()),
        "terminal_vs_upper": int((d["literal"] != d["upper"]).sum()),
        "oracle": int(g["literal"].max(1).sum()),
        "equal_pairs": int(ties.sum()),
        "discordant_pairs": int(discord.sum()),
        "discordant_founders": int(discord.any(1).sum()),
        "multiple_eligible": int((allowed.sum(1) > 1).sum()),
        "possible_gain_cases": int(sum(potential > 0)),
        "possible_gain": int(potential.sum()),
        "possible_loss_cases": int(((y < direct[:, None]) & allowed).any(1).sum()),
        "rank1_same_price": bool(
            np.array_equal(
                g["action"][np.arange(n), base],
                g["action"][np.arange(n), chosen["temporal_tie"]],
            )
        ),
    }
    check(data["rank1_same_price"], "different price")
    draw = np.random.default_rng(91281).integers(n, size=(4000, n))
    err = np.abs(pred["direct"][:, :, -1] - y).mean(1)
    for k in ["rank1", "profiles", "snapshot", "raw", "full"]:
        change = err - np.abs(pred[k][:, :, -1] - y).mean(1)
        data["mae_gain." + k] = [
            rounded(change.mean()),
            *eg.interval(change, draw, True),
        ]
    return data


def aggregate(early, pred, chosen, ctrl, grid, g):
    quality = []
    for label, group in [("primary", pred), ("control", ctrl), ("grid", grid)]:
        for name, p in group.items():
            for h, k in enumerate(STAGES):
                truth = g[k][:, : sp.H]
                z = p[:, :, min(h, 2)]
                quality.append(
                    {
                        "group": label,
                        "model": name,
                        "stage": k,
                        **accuracy(early, z, truth, pred["direct"][:, :, min(h, 2)]),
                    }
                )
    terminal = {(r["group"], r["model"]): r for r in quality if r["stage"] == "literal"}
    idx = np.arange(len(early))
    base = chosen["direct"]

    def summary(label, group):
        rows = []
        for name, p in group.items():
            keys = {"index": name}
            if label == "grid":
                keys.update(zip(design.HEADER, flow_grid.ALL[name], strict=True))
            z = p[:, :, -1]
            metrics = terminal[label, name]
            keys.update(
                {
                    k: v
                    for k, v in metrics.items()
                    if k not in ("group", "model", "stage")
                }
            )
            for prefix, c in (
                ("free", fp.choose(z)),
                ("fixed", fp.tie(base, early, z)),
            ):
                delta = g["literal"][idx, c] - g["literal"][idx, base]
                keys.update(
                    {
                        prefix + "_changed": int(sum(c != base)),
                        prefix + "_wins": int(sum(delta > 0)),
                        prefix + "_losses": int(sum(delta < 0)),
                        prefix + "_delta": int(delta.sum()),
                        prefix + "_digest": ep.sha(c.astype("<i4").tobytes()),
                    }
                )
            rows.append(keys)
        return rows

    return quality, summary("control", ctrl), summary("grid", grid)


def bins(run, early, g):
    rows = []
    for name in flow_grid.MODULES:
        with np.load(run / "grid" / name / "readouts.npz", allow_pickle=False) as data:
            for index in data.files:
                if index.startswith("cut"):
                    continue
                z = data[index]
                edges = data["cut" + index]
                for j in range(z.shape[-1]):
                    x = z[:, :, j]
                    b = np.searchsorted(np.unique(edges[:, j]), x, side="left")
                    for v in np.unique(b):
                        mask = b == v
                        y = g["literal"][:, : sp.H][mask]
                        rows.append(
                            {
                                "index": index,
                                "channel": j,
                                "bin": v,
                                "count": int(mask.sum()),
                                "founders": int(mask.any(1).sum()),
                                "mean_value": rounded(x[mask].mean()),
                                "flat": int((early[mask] == 0).sum()),
                                "wins": int(sum(y > 0)),
                                "reversals": int(sum((early[mask] > 0) & (y < 0))),
                                **{
                                    k: rounded(g[k][:, : sp.H][mask].mean())
                                    for k in (*eg.STAGES, "literal")
                                },
                            }
                        )
    return rows


def families(rows):
    groups = {}
    for r in rows:
        for k in design.HEADER:
            groups.setdefault((k, r[k]), []).append(r)
    result = []
    for (field, key), group in groups.items():
        row = {"field": field, "key": key, "count": len(group)}
        for k in ["mae", "tie_mae", "hits", "free_delta", "fixed_delta"]:
            a = np.array([r[k] for r in group])
            row[k + "_min"], row[k + "_median"], row[k + "_max"] = map(
                rounded, (a.min(), np.median(a), a.max())
            )
        for mode in ("free", "fixed"):
            row[mode + "_policies"] = len({r[mode + "_digest"] for r in group})
            row[mode + "_ahead"] = sum(r[mode + "_delta"] > 0 for r in group)
        result.append(row)
    return result


def grade(run, verify):
    cases, early, pred, chosen, ctrl, grid, d, g = cohort(run)
    counts = diagnostics(early, pred, chosen, g, d)
    policies = report_policies(chosen, g, d)
    decisions = [
        {
            "case": c,
            "model": k,
            "choice": sp.ALL[v[i]],
            **{s: int(g[s][i, v[i]]) for s in (*eg.STAGES, "literal")},
            "regret": int(g["literal"][i].max() - g["literal"][i, v[i]]),
        }
        for k, v in chosen.items()
        for i, c in enumerate(cases)
    ]
    stats, controls, rows = aggregate(early, pred, chosen, ctrl, grid, g)
    files = {
        "policies.tsv": ep.tsv(policies),
        "decisions.tsv": ep.tsv(decisions),
        "cohort.json": ep.encode(counts),
        "accuracy.tsv": ep.tsv(stats),
        "grid.tsv": ep.tsv(rows),
        "families.tsv": ep.tsv(families(rows)),
        "controls.tsv": ep.tsv(controls),
        "bins.tsv": ep.tsv(bins(run, early, g)),
    }
    manifest = {
        "input": ep.pins(run, ["lock.json", "fresh/actions/held/SUMMARY.json"]),
        "source": ep.pins(ep.SOURCE, ["flow_grade.py", "geo_grade.py"]),
        "files": {k: ep.sha(v) for k, v in files.items()},
    }
    files["manifest.json"] = ep.encode(manifest)
    ep.publish(run / "grades", files, verify)
    print(counts)
    print(*[r for r in policies if r["model"] in ("direct", "temporal_tie")], sep="\n")


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("run", type=Path)
    cli.add_argument("--verify", action="store_true")
    args = cli.parse_args()
    grade(args.run, args.verify)
