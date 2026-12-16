"""Audit signed forecasts and paid choices after native external validation."""

import argparse
import json
from pathlib import Path

import numpy as np

import diverge_grade as dg
import geo_panel as ep
import next_paid as f
import next_paid_menu as data
import survive_predict as sp
from directed_geometry import check
from next_paid import I, J

MODELS = (*f.METHODS, "quartet")
PRIMARY = ("increment_mse", "reversal_brier", "pair_total")
PAIRS = (
    ("direct", "trajectory"),
    ("spectral", "raw"),
    ("spectral", "shuffle"),
    ("spectral", "direct"),
    ("direct", "law"),
    ("trajectory", "law"),
    ("release", "law"),
    ("quartet", "direct"),
    ("quartet", "law"),
)
MEANS = {
    "increment_mse",
    "reversal_brier",
    "gain_mse",
    "pair_gain_mse",
    "price_mae",
    "price_mse",
    "pair_price_mse",
    "actual_increment_mse",
    "actual_flip_brier",
    "actual_mae",
    "win_brier",
    "actual_hit_mse",
}
N = data.TEST[1]
A = np.arange(N)


def load(q):
    base = q / "paid"
    _, held = f.read(q)
    lock = json.loads((base / "freeze.json").read_bytes())
    check(lock["plan"] == f.PLAN and lock["actions"] == sp.ALL, "lock")
    ep.require_pins(base, lock["files"])
    ep.require_pins(base, lock["menus"])
    ep.require_pins(ep.SOURCE, lock["sources"])
    start = json.loads((q / "schedule/producer/start.json").read_bytes())
    check(
        start[str(base / "freeze.json")] == ep.sha((base / "freeze.json").read_bytes()),
        "unsealed choices",
    )
    out = f.base.read(base / "prices.npz")
    check(
        ep.tsv(f.choices(out)) == (base / "choices.tsv").read_bytes(), "changed policy"
    )
    extra = json.loads((base / "quartet/freeze.json").read_bytes())
    ep.require_pins(base, extra["inputs"])
    ep.require_pins(ep.SOURCE, extra["sources"])
    ep.require_pins(base / "quartet", extra["files"])
    v = f.base.read(base / "quartet/prices.npz")
    for k in ("codes", "weights"):
        check(
            np.array_equal(out[k], v[k]) and np.array_equal(v[k], held[k]),
            "changed scenarios",
        )
    return out | v


def observed(q, out):
    base = q / "fresh/physical"
    y = data.label(q, N)
    raw = sp.read_rows(q / data.LEDGER)
    table = {(r["case"], r["candidate_id"]): r for r in raw}
    proof = []
    chosen = []
    expected = sp.read_rows(q / "paid/held/cases.tsv")
    for i, line in enumerate((base / "test.jsonl").read_bytes().splitlines()):
        record = ep.capture((base, data.TEST[0], json.loads(line)))
        case = record["row"]["case"]
        check(
            ep.sha(ep.encode(record["literals"])) == expected[i]["literals"],
            "prefix mismatch",
        )
        suffix = (base / "inputs" / case / "4.pb").read_bytes()
        ids = data.decode_scenario(record, suffix, False)
        check(
            (out["codes"][i, ids] == out["codes"][i, ids[0]]).all(),
            "duplicate scenarios",
        )
        chosen.append(ids[0])
        for a, name in enumerate(sp.ALL):
            r = table[case, name]
            stem = q / "schedule/producer/actions/held/runs" / case / name
            receipt = json.loads((stem / "check.stdout").read_bytes())
            ordinal = 3 + len(
                next(t["paths"] for t in record["row"]["candidates"] if t["id"] == name)
            )
            check(
                (stem / "run" / f"donor-{ordinal:06}.pb").read_bytes() == suffix,
                "donor mismatch",
            )
            check(
                receipt["scope"] == "all_topologies"
                and receipt["best_checked"]["TOTAL"] == y[i, a, 4]
                and receipt["best_checked"]["literal_sha256"] == r["output_sha"]
                and (
                    receipt["lower_bound"] is None
                    or receipt["lower_bound"] <= y[i, a, 4]
                ),
                "unchecked branch",
            )
            proof.append(
                {
                    "case": case,
                    "candidate_id": name,
                    "scenarios": ",".join(map(str, ids)),
                    "donor_sha": ep.sha(suffix),
                    "receipt": ep.sha(ep.encode(receipt)),
                    **{
                        k: r[k]
                        for k in (
                            "producers",
                            "arrival",
                            "search1",
                            "search2",
                            "search3",
                            "search4",
                            "floor",
                            "work",
                        )
                    },
                    **{
                        f"probe{t}": v
                        for t, v in enumerate(out["quartet_path"][i, ids[0], a])
                    },
                }
            )
    check(len(chosen) == N, "coverage")
    return y, np.array(chosen), proof


def reversal(initial, final):
    return (initial[..., I] - initial[..., J]) * (final[..., I] - final[..., J]) < 0


def gain(price):
    return price[..., [-1]] - price


def metrics(out, m, y, ix, work, floor):
    w = out["weights"]
    end = out[m]
    terminal = y[:, :, 4]
    pure = y[:, :, 2]
    true_flip = reversal(pure, terminal)
    start = out[m + "_path"][:, :, :, 2]
    check(np.array_equal(end, out[m + "_path"][:, :, :, 4]), "inconsistent prices")

    def average(z):
        return np.einsum("ns,nsa->na", w, z)

    single = average(end)
    pair = average(np.minimum(end[:, :, I], end[:, :, J]))
    prob = average(out[m + "_flip"])
    current = np.round(single, 8)
    a = np.where(current.min(1) == current[:, -1], sp.H, current.argmin(1))
    b = np.round(pair, 8).argmin(1)
    actual = terminal[A, a]
    price = np.minimum(terminal[:, I], terminal[:, J])
    picked = price[A, b]
    optimum = terminal.min(1)
    act = end[A, ix]
    err = single - terminal
    winning = gain(terminal) > 0
    target = gain(terminal) - gain(pure)

    def mse(diff):
        return (diff**2).mean(1)

    def action(diff):
        return mse(diff[:, : sp.H])

    def charged(x):
        return x[A, I[b]] + x[A, J[b]]

    hit = average((gain(end) > 0).astype(float))
    best = np.where(act.min(1) == act[:, -1], sp.H, act.argmin(1))
    return {
        "a": a,
        "b": b,
        "single_total": actual,
        "pair_total": picked,
        "single_regret": actual - optimum,
        "pair_regret": picked - optimum,
        "single_hits": (actual == optimum).astype(int),
        "pair_hits": (picked == optimum).astype(int),
        "single_work": work[A, a],
        "pair_work": charged(work),
        "pair_floor_miss": (
            np.maximum(floor[A, I[b]], floor[A, J[b]]) < floor.max(1)
        ).astype(int),
        "increment_mse": action(average(gain(end) - gain(start)) - target),
        "reversal_brier": mse(prob - true_flip),
        "price_mae": np.abs(err).mean(1),
        "price_mse": mse(err),
        "pair_price_mse": mse(pair - price),
        "gain_mse": action(gain(single) - gain(terminal)),
        "pair_gain_mse": mse(single[:, [-1]] - pair - (terminal[:, [-1]] - price)),
        "win_brier": action(hit - winning),
        "actual_mae": np.abs(act - terminal).mean(1),
        "actual_increment_mse": action(gain(act) - gain(start[A, ix]) - target),
        "actual_flip_brier": mse(out[m + "_flip"][A, ix] - true_flip),
        "actual_regret": terminal[A, best] - optimum,
    }, prob


def paired(stats):
    draws = np.random.default_rng(491635).integers(N, size=(5000, N))
    weights = np.stack([np.bincount(v, minlength=N) for v in draws])
    rows = []
    for new, base in PAIRS:
        a, b = stats[new], stats[base]
        for k in (
            *PRIMARY,
            "single_total",
            "gain_mse",
            "pair_gain_mse",
            "price_mae",
            "pair_work",
            "actual_increment_mse",
            "actual_flip_brier",
            "actual_regret",
            "win_brier",
        ):
            d = b[k] - a[k]
            if k in MEANS:
                d = d / N
            lo, hi = np.quantile(weights @ d, [1 / 240, 239 / 240])
            leave = (d.sum() - d) * (N / (N - 1) if k in MEANS else 1)
            rows.append(
                {
                    "model": new,
                    "control": base,
                    "metric": k,
                    "primary": int((new, base) in PAIRS[:2] and k in PRIMARY),
                    "saving": d.sum(),
                    "lo": lo,
                    "hi": hi,
                    "omit_low": leave.min(),
                    "omit_high": leave.max(),
                    "won": (d > 0).sum(),
                    "lost": (d < 0).sum(),
                    "tied": (d == 0).sum(),
                    "changed_one": (a["a"] != b["a"]).sum(),
                    "changed_pair": (a["b"] != b["b"]).sum(),
                }
            )
    return rows


def run(q, verify):
    out = load(q)
    y, ix, proof = observed(q, out)

    def values(k):
        return np.array([int(r[k] or -1) for r in proof]).reshape(N, 12)

    work, floor = values("work"), values("floor")
    truth = reversal(y[:, :, 2], y[:, :, 4])
    rows = []
    stats = {}
    summary = []
    calibration = []
    for m in MODELS:
        s, p = metrics(out, m, y, ix, work, floor)
        stats[m] = s
        for i in A:
            b = s["b"][i]
            rows.append(
                {
                    "model": m,
                    "case": f"test-{i:03}",
                    "single": sp.ALL[s["a"][i]],
                    "first": sp.ALL[I[b]],
                    "second": sp.ALL[J[b]],
                    **{k: v[i] for k, v in s.items() if k not in ("a", "b")},
                }
            )
        summary.append(
            {
                "model": m,
                **{
                    k: (v.mean() if k in MEANS else v.sum())
                    for k, v in s.items()
                    if k not in ("a", "b")
                },
                "auc": dg.auc(truth.ravel(), p.ravel()),
                "expected_flip": p.sum(),
            }
        )
        calibration.extend(
            {"model": m, **r} for r in dg.reliability(truth.ravel(), p.ravel())
        )
    contrasts = paired(stats)
    files = {
        k + ".tsv": ep.tsv(v)
        for k, v in [
            ("founders", rows),
            ("summary", summary),
            ("paired", contrasts),
            ("calibration", calibration),
            ("audit", proof),
        ]
    }
    ambiguous = out["alternatives"][A, ix, :, 0] != out["alternatives"][A, ix, :, 1]
    same = out["codes"][A, ix]
    same = same[:, I] == same[:, J]
    info = {
        "cases": N,
        "branches": len(proof),
        "different_word": int((~same).sum()),
        "word_disagreement": int((same & (y[:, I, 4] != y[:, J, 4])).sum()),
        "reversals": int(truth.sum()),
        "reversal_founders": int(truth.any(1).sum()),
        "increment_nonzero": int((gain(y[:, :, 2]) != gain(y[:, :, 4])).sum()),
        "stage_errors": (out["quartet_path"][A, ix] != y).sum((0, 1)).tolist(),
        "tie_ambiguous": int(ambiguous.sum()),
        "hold": int(y[:, -1, 4].sum()),
        "optimum": int(y[:, :, 4].min(1).sum()),
        "producers": sorted({r["producers"] for r in proof}),
        "inputs": ep.pins(
            q,
            [
                "paid/freeze.json",
                "paid/quartet/freeze.json",
                "schedule/producer/start.json",
                data.LEDGER,
            ],
        ),
        "source": ep.pins(ep.SOURCE, ["next_paid_grade.py", "diverge_grade.py"]),
        "files": {k: ep.sha(v) for k, v in files.items()},
    }
    files["report.json"] = ep.encode(info)
    ep.publish(q / "paid/grade", files, verify)
    print(info)
    for r in summary:
        print(
            r["model"],
            *(
                round(float(r[k]), 5)
                for k in (
                    *PRIMARY,
                    "single_total",
                    "actual_mae",
                    "actual_regret",
                    "auc",
                )
            ),
        )
    for r in contrasts:
        if r["primary"]:
            print(r["model"], r["metric"], r["saving"], r["lo"], r["hi"])


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("q", type=Path)
    cli.add_argument("--verify", action="store_true")
    args = cli.parse_args()
    run(args.q.resolve(), args.verify)
