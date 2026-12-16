"""Audit locked trajectory forecasts and compare policies, one vote per founder."""

import argparse
import json
from pathlib import Path

import numpy as np

import adapt_spectrum as fit
import adapt_spectrum_menu as menu
import diverge_grade as dg
import geo_panel as ep
import survive_predict as sp
from adapt_spectrum import I, J, N
from directed_geometry import check

PRIMARY = ("residual_mse", "brier", "pair_total")
MEANS = {
    "residual_mse",
    "brier",
    "pair_mse",
    "gain_mse",
    "pair_excess_mse",
    "gain_mae",
    "gain_error",
    "prob_error",
    "tie_brier",
    "pair_mae",
}
COMPARISONS = (
    ("spectral", "raw"),
    ("spectral", "shuffle"),
    ("spectral", "direct"),
    ("spectral", "law"),
    ("raw", "direct"),
    ("raw", "law"),
    ("direct", "law"),
    ("word_spectral", "word_raw"),
    ("word_spectral", "word_shuffle"),
    ("word_spectral", "word_direct"),
    ("word_spectral", "spectral"),
    ("word_spectral", "law"),
    ("word_raw", "raw"),
    ("word_raw", "word_direct"),
    ("word_raw", "law"),
    ("word_direct", "direct"),
    ("word_direct", "law"),
)


def load(q):
    folder = q / "spectrum"
    lock = json.loads((folder / "freeze.json").read_bytes())
    check(
        lock["actions"] == sp.ALL
        and lock["plan"] == fit.PLAN
        and lock["scopes"] == fit.SCOPES,
        "conditions",
    )
    ep.require_pins(folder, lock["files"])
    ep.require_pins(folder, lock["menu"])
    ep.require_pins(ep.SOURCE, lock["source"])
    ep.require_pins(q.parent / menu.PRIOR, lock["archive"])
    meta = json.loads((folder / "menu.json").read_bytes())
    ep.require_pins(folder, meta["files"])
    ep.require_pins(ep.SOURCE, meta["source"])
    check(
        meta["manifest"] == ep.sha((q / "fresh/physical/test.jsonl").read_bytes()),
        "changed input",
    )
    forecasts = fit.read(folder / "predictions.npz")
    check(
        fit.choices(forecasts) == (folder / "choices.tsv").read_bytes(),
        "changed policy",
    )
    return forecasts, fit.read(folder / "preview.npz")


def panel_data(q, panel, proxy):
    base = q / "schedule" / panel
    n = fit.SCOPES[panel]
    lock = q / "spectrum/freeze.json"
    check(
        json.loads((base / "start.json").read_bytes())[str(lock)]
        == ep.sha(lock.read_bytes()),
        "start pin",
    )
    rows = sp.read_rows(base / "actions/held.tsv")
    by = {(r["case"], r["candidate_id"]): r for r in rows}
    keys = [(f"test-{c:03}", a) for c in range(n) for a in sp.ALL]
    check(len(keys) == len(rows) == len(by) and set(keys) == set(by), "coverage")

    def field(name, typ=int):
        return np.array([by[x][name] for x in keys], dtype=typ).reshape(n, N)

    for case, action in keys:
        branch = base / "actions/held/runs" / case / action
        receipt = json.loads((branch / "check.stdout").read_bytes())
        row = by[case, action]
        check(
            receipt["scope"] == "all_topologies"
            and receipt["best_checked"]["TOTAL"]
            == int(row["literal"])
            == int(row["score"])
            == int(row["search4"])
            and receipt["best_checked"]["literal_sha256"] == row["output_sha"]
            and (
                receipt["lower_bound"] is None
                or receipt["lower_bound"] <= int(row["literal"])
            ),
            "wrong winner",
        )
        check(
            row["producers"].split(",")[:4] == ["pure"] * 4, "different search prefix"
        )
    check(
        np.array_equal(
            field("prefix")[:, : sp.H] - field("action")[:, : sp.H],
            proxy["direct"][:n, :, 0],
        ),
        "costs",
    )
    check(
        (field("prefix_sha", str) == field("prefix_sha", str)[:, [0]]).all(),
        "mismatched siblings",
    )
    data = {
        k: field(k)
        for k in (
            "arrival",
            "action",
            "search1",
            "search2",
            "search3",
            "search4",
            "work",
            "proof_work",
            "verify_work",
            "producer_work",
        )
    }
    data["cpu"] = field("solve_cpu", float) + field("check_cpu", float)
    data["floor"] = np.array([int(by[x]["floor"] or "-1") for x in keys]).reshape(n, N)
    return data


def alignment(q, verify):
    """Check that the mixed panel's fourth job is the matched pure endpoint."""
    files = [f"schedule/{p}/actions/held.tsv" for p in fit.SCOPES]
    a, b = (
        {(r["case"], r["candidate_id"]): r for r in sp.read_rows(q / name)}
        for name in files
    )
    check(len(b) == N * fit.SCOPES["producer"] and set(b) <= set(a), "matched cases")
    for k, v in b.items():
        check(
            all(
                a[k][z] == v[z]
                for z in ("prefix_sha", "action", "arrival_sha", "arrival")
            )
            and a[k]["search2"] == v["search1"]
            and a[k]["search4"] == v["search2"],
            "different pure run",
        )
    ep.publish(
        q / "spectrum",
        {"alignment.json": ep.encode({"matched": len(b), "ledger": ep.pins(q, files)})},
        verify,
    )


def labels(y, proxy):
    n = len(y["search4"])
    strength = proxy["scores"][:n]
    codes = proxy["codes"][:n]
    stages = ("arrival", "search1", "search2", "search3", "search4")
    # Price alignment is a support check, independent of the actual donor ID.
    target = y["search4"][:, [sp.H]] - y["search4"]
    same_column = (codes[:, :, I] == codes[:, :, J]).all(1)
    viable = [
        (0, "arrival"),
        (1, "search1"),
        (2, "search2"),
        (3, "search3"),
        (4, "search4"),
    ]
    if n == fit.SCOPES["producer"]:
        viable = [(0, "arrival"), (2, "search1"), (4, "search2")]
    ok = np.ones(strength.shape[:2], dtype=bool)
    for t, k in viable:
        ok &= (strength[:, :, :, t] == y[k][:, None, :]).all(2)
    # An out-of-support path is a forecast error. Keep it in every endpoint.
    pure = y[viable[-1][1]]
    delta = target - (pure[:, [sp.H]] - pure)
    return {
        "gain": target,
        "increment": delta,
        "win": target > 0,
        "pair": np.maximum(target[:, I], target[:, J]),
        "same": same_column,
        "offer_positive": int((target > 0).sum()),
        "different_word_groups": int(sum(len(np.unique(c.T, axis=0)) for c in codes)),
        "observed_alias_disagreement": int(
            (same_column & (target[:, I] != target[:, J])).sum()
        ),
        "same_pairs": int(same_column.sum()),
        "work_different": int(
            (same_column & (y["work"][:, I] != y["work"][:, J])).sum()
        ),
        "changed_gain": int((delta != 0).sum()),
        "changes_winner": int(((delta - target < 0) != (target > 0)).sum()),
        "positive_founders": int((target.max(1) > 0).sum()),
        "ambiguous": int((ok.sum(1) > 1).sum()),
        "off_support": int((~ok.any(1)).sum()),
        "oracle": int(y[stages[-1]].min(1).sum()),
        "hold": int(y["search4"][:, sp.H].sum()),
    }


def extract(f, panel, mode):
    return [f[f"{panel}_{mode}_{k}"] for k in ("gain", "prob", "pair", "correction")]


def metrics(f, panel, mode, y, t):
    g, p, j, r = extract(f, panel, mode)
    n = len(g)
    q = np.arange(n)
    check(
        g.shape == (n, N)
        and j.shape == (n, len(I))
        and (p >= 0).all()
        and (p <= 1).all()
        and (g[:, -1] == 0).all()
        and (p[:, -1] == 0).all(),
        "invalid margin",
    )
    single = np.where(g.max(1) > 0, g.argmax(1), sp.H)
    pair = j.argmax(1)
    a, b = I[pair], J[pair]
    total = y["search4"]
    selected = total[q, single]
    result = np.minimum(total[q, a], total[q, b])
    optimum = total.min(1)
    hold = total[:, sp.H]

    def measured(k):
        return y[k][q, a] + y[k][q, b]

    gain_err = (g - t["gain"])[:, : sp.H]
    prob_err = (p - t["win"])[:, : sp.H]
    inc_err = (r - t["increment"])[:, : sp.H]
    correction = j - np.maximum(g[:, I], g[:, J])
    check(correction.min() > -1e-8, "negative incremental value")
    # If only the member forecast strongest by this policy had been run,
    # what extra gain would the other member have provided?
    head = np.where(g[:, I] >= g[:, J], I, J)
    rescue = t["pair"] - t["gain"][q[:, None], head]
    off = t["same"] & (g[:, I] != g[:, J])
    miss = np.maximum(y["floor"][q, a], y["floor"][q, b]) < y["floor"].max(1)
    return {
        "single": single,
        "pair": pair,
        "single_total": selected,
        "pair_total": result,
        "single_regret": selected - optimum,
        "pair_regret": result - optimum,
        "submit": (single != sp.H).astype(int),
        "single_hits": (selected == optimum).astype(int),
        "pair_hits": (result == optimum).astype(int),
        "selected_pair_gain": hold - result,
        "pair_lost_floor": miss.astype(int),
        "second_benefit": rescue[q, pair],
        "single_work": y["work"][q, single],
        "pair_work": measured("work"),
        "pair_proof": measured("proof_work"),
        "pair_verify": measured("verify_work"),
        "pair_producer": measured("producer_work"),
        "pair_cpu": measured("cpu"),
        "single_cpu": y["cpu"][q, single],
        "gain_error": gain_err.mean(1),
        "gain_mse": (gain_err**2).mean(1),
        "gain_mae": np.abs(gain_err).mean(1),
        "residual_mse": (inc_err**2).mean(1),
        "prob_error": prob_err.mean(1),
        "brier": (prob_err**2).mean(1),
        "pair_mse": ((j - t["pair"]) ** 2).mean(1),
        "pair_mae": np.abs(j - t["pair"]).mean(1),
        "pair_excess_mse": ((correction - rescue) ** 2).mean(1),
        "alias_splits": off.sum(1),
        "selected_alias_pair": t["same"][q, pair].astype(int),
    }


def paired(panel, results):
    n = fit.SCOPES[panel]
    draws = np.random.default_rng(813327).integers(n, size=(5000, n))
    weights = np.stack([np.bincount(d, minlength=n) for d in draws])
    rows = []
    for new, base in COMPARISONS:
        if new not in results:
            continue
        a, b = results[new], results[base]
        for k in (
            *PRIMARY,
            "single_total",
            "gain_mse",
            "pair_mse",
            "pair_excess_mse",
            "pair_work",
            "pair_lost_floor",
        ):
            diff = b[k] - a[k]
            if k in MEANS:
                diff = diff / n
            dist = weights @ diff
            value = float(diff.sum())
            drop = value - diff
            if k in MEANS:
                drop *= n / (n - 1)
            lo, hi = np.quantile(dist, [1 / 120, 119 / 120])
            rows.append(
                {
                    "challenger": new,
                    "control": base,
                    "endpoint": k,
                    "primary": int(
                        panel == "producer"
                        and (new, base) == COMPARISONS[0]
                        and k in PRIMARY
                    ),
                    "gain": value,
                    "lo": lo,
                    "hi": hi,
                    "omit_min": drop.min(),
                    "omit_max": drop.max(),
                    "changed_single": (a["single"] != b["single"]).sum(),
                    "changed_pair": (a["pair"] != b["pair"]).sum(),
                    "won": (diff > 0).sum(),
                    "lost": (diff < 0).sum(),
                    "tied": (diff == 0).sum(),
                }
            )
    return rows


def run(q, panel, verify):
    f, preview = load(q)
    y = panel_data(q, panel, preview)
    t = labels(y, preview)
    sizes = {k: v for k, v in t.items() if not isinstance(v, np.ndarray)}
    stats = {mode: metrics(f, panel, mode, y, t) for mode in fit.modes(panel)}
    rows = []
    overall = []
    calibration = []
    for mode, d in stats.items():
        for i, k in enumerate(d["pair"]):
            rows.append(
                {
                    "model": mode,
                    "case": f"test-{i:03}",
                    "action": sp.ALL[d["single"][i]],
                    "first": sp.ALL[I[k]],
                    "second": sp.ALL[J[k]],
                    **{key: z[i] for key, z in d.items()},
                }
            )
        total = {
            k: (v.mean() if k in MEANS else v.sum())
            for k, v in d.items()
            if k not in ("single", "pair")
        }
        truth = t["win"][:, : sp.H].ravel()
        p = extract(f, panel, mode)[1][:, : sp.H].ravel()
        overall.append({"model": mode, **total, "auc": dg.auc(truth, p)})
        calibration.extend({"model": mode, **row} for row in dg.reliability(truth, p))
    contrasts = paired(panel, stats)
    files = {
        k + ".tsv": ep.tsv(v)
        for k, v in (
            ("founders", rows),
            ("summary", overall),
            ("paired", contrasts),
            ("calibration", calibration),
        )
    }
    seal = {
        "study": panel,
        "cases": fit.SCOPES[panel],
        **sizes,
        "inputs": ep.pins(
            q,
            [
                "spectrum/freeze.json",
                f"schedule/{panel}/start.json",
                f"schedule/{panel}/actions/held.tsv",
            ],
        ),
        "source": ep.pins(ep.SOURCE, ["adapt_spectrum_grade.py", "diverge_grade.py"]),
        "files": {k: ep.sha(v) for k, v in files.items()},
    }
    files["report.json"] = ep.encode(seal)
    ep.publish(q / "spectrum" / panel, files, verify)
    print(files["report.json"].decode())
    for r in overall:
        print(
            r["model"],
            *(round(float(r[k]), 5) for k in (*PRIMARY, "single_total", "pair_work")),
        )
    for r in contrasts:
        if r["primary"]:
            print(r["endpoint"], r["gain"], r["lo"], r["hi"])


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("q", type=Path)
    cli.add_argument("--panel", choices=list(fit.SCOPES))
    cli.add_argument("--verify", action="store_true")
    args = cli.parse_args()
    root = args.q.resolve()
    for cohort in [args.panel] if args.panel else fit.SCOPES:
        run(root, cohort, args.verify)
    if not args.panel:
        alignment(root, args.verify)
