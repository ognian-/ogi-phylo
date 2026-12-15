"""E0–E2. Fit on 200 two-job development menus. Seal fresh choices before grading.

The fresh response table is deliberately outside this module's inputs.
"""

import argparse
import json
from pathlib import Path

import geo_panel as panel
import numpy as np
import survive_predict as sp
import temporal_operator as rr
from directed_geometry import check

# List every extension relative to the same direct price history model.
HULL = ("volume", "isotropic", "conditional", "margin", "arrival")
PATH = ("path", "first")
STAR = (*PATH, "side", "local", "correction", "shared")
SHEAF = ("raw", "heat", "resolvent")
BLEND = ("direct", "opportunity", "shared", "sheaf")
CHEAP = ("direct", "volume", "path", "raw")
PLAN = {
    "training": "200 complete two-job founders from 7719301 and 7719302. Apply the two-job forecasts unchanged at jobs three and four.",
    "test": "60 new founders from 7719303. One terminal choice including hold per family and founder.",
    "primary": "combined vs direct at job 4, smaller checked tree regret against the best measured offer including hold. Positive direct minus combined favors geometry.",
    "decision": "Expected net gain above 0.5 or hold. Ties in frozen candidate order. Average the four forecasts, not their chosen actions.",
    "blend": BLEND,
    "cheap_blend": CHEAP,
    "ridge_sign": sp.PLAN["ridge"],
    "secondary": "Every other comparison exploratory, including intermediate jobs, cost, calibration, tie breaking, and proof progress.",
    "uncertainty": "4000 paired whole-founder resamples, 95% percentile intervals, seed 715.",
    "eligibility": "Every action and forecast must have a checked outcome, intact prefix and two endpoints before scoring.",
}


def training(run, records, direct):
    rows = sp.read_rows(run / "panel/historical.tsv")
    by = {(r["uid"], r["candidate_id"]): r for r in rows}
    keys = [(r["uid"], a) for r in records if r["role"] == "train" for a in sp.ALL]
    check(
        set(keys) == set(by) and len(rows) == len(keys),
        "incomplete development responses",
    )

    def matrix(k):
        return np.array([int(by[key][k]) for key in keys], float).reshape(
            -1, len(sp.ALL)
        )

    def gain(k):
        y = matrix(k)
        return y[:, [-1]] - y[:, : sp.H]

    y = np.stack([gain(k) for k in ("arrival", "search1", "literal")], -1)
    check(np.array_equal(gain("action"), direct[: len(y), :, 0]), "training prices")
    return y, matrix("delta")[:, : sp.H]


def stack(blocks, module, keys):
    return np.concatenate([blocks[module + "." + k] for k in keys], axis=2)


def designs(blocks):
    d = blocks["direct.price"]

    def add(module, keys):
        return np.concatenate((d, stack(blocks, module, keys)), axis=2)

    yield "direct", d
    yield "immediate", d[:, :, :2]
    for i, k in enumerate(
        ("volume", "isotropic", "conditional", "margin", "opportunity"), 1
    ):
        yield k, add("hull", HULL[:i])
    # Isolate possible arrivals even in the absence of the other hull features.
    yield "arrival_only", add("hull", ("arrival",))
    for k in ("path", "side", "local", "correction", "shared"):
        keys = PATH if k == "path" else (*PATH, k)
        yield k, add("stars", keys)
    yield "independent", add("stars", STAR[:-1])
    yield "joint_stars", add("stars", STAR)
    for k in (
        "raw",
        "scalar",
        "heat",
        "resolvent",
        "shuffle",
        "scalar_resolvent",
        "shuffle_resolvent",
    ):
        yield k, add("sheaf", ("raw",) if k == "raw" else ("raw", k))
    yield "sheaf", add("sheaf", SHEAF)
    # A matched permutation holds all snapshots and direct inputs fixed
    # and breaks which offer receives the extra evidence.
    joined = np.concatenate(
        [
            stack(blocks, m, k)
            for m, k in (("hull", HULL), ("stars", STAR), ("sheaf", SHEAF))
        ],
        axis=2,
    )
    yield "all", np.concatenate([d, joined], axis=2)
    rng = np.random.default_rng(5911)
    permuted = np.stack([menu[rng.permutation(sp.H)] for menu in joined])
    yield "permuted", np.concatenate([d, permuted], axis=2)


def fit_models(blocks, y, cost):
    n = len(y)
    d = blocks["direct.price"]
    m = len(d) - n
    export = {}
    results = {}

    def flat(a):
        return a.reshape(-1, a.shape[-1])

    for name, x in designs(blocks):
        weights = {}
        terminal = sp.fit(x[:n], y[:, :, -1], cost, x[n:], export=weights)
        # Forecast the first two checkpoints separately. There are no
        # reversal examples at arrival, so use signed ridge on both.
        a, b = sp.scaled(flat(x[:n]), flat(x[n:]))
        w = sp.ridge(a, flat(y)[:, :2], 0.1)
        early = (b @ w).reshape(m, sp.H, 2)
        export[name] = {
            "sign": weights,
            "ridge": w.tolist(),
            "columns": x.shape[-1],
            "mean": flat(x[:n]).mean(0).tolist(),
            "std": flat(x[:n]).std(0).tolist(),
        }
        results[name] = np.dstack(
            (early, terminal["net"], terminal["loss"], terminal["win"])
        )
        if name == "all":
            extra = x[:, :, d.shape[-1] :]
    for name, ids in (("combined", BLEND), ("cheap_combined", CHEAP)):
        results[name] = np.mean([results[k] for k in ids], 0)
    # Additional direct vs cross-fitted residual rank controls for all horizons.
    # These are signed forecasts, not probability models.
    for rank in (0, 1, 2, None):
        name = "residual_" + ("full" if rank is None else str(rank))
        model = rr.fit(
            flat(d[:n]),
            flat(extra[:n]),
            flat(y),
            np.repeat(np.arange(n), sp.H),
            rank=rank,
        )
        export[name] = model.to_dict()
        results[name] = rr.predict(model, flat(d[n:]), flat(extra[n:])).reshape(
            m, sp.H, 3
        )
    return results, export


def choose(net):
    check(net.shape[1] == sp.H and np.isfinite(net).all(), "invalid nomination")
    return np.where(net.max(1) > 0.5, net.argmax(1), sp.H)


def policies(results, early):
    pred = {k: choose(v[:, :, 2]) for k, v in results.items()}
    direct = pred["direct"]
    # Preserve the direct choice of holding and the selected immediate price.
    tie = (
        early
        == np.column_stack([early, np.zeros(len(early))])[
            np.arange(len(early)), direct, None
        ]
    )
    rerank = np.where(tie, results["combined"][:, :, 2], -np.inf).argmax(1)
    pred.update(
        combined_tie=np.where(direct == sp.H, sp.H, rerank),
        greedy=early.argmax(1),
        hold=np.full(len(early), sp.H),
    )
    return pred


def run_lock(run, verify):
    records, blocks = panel.load(run)
    y, cost = training(run, records, blocks["direct.price"])
    records = records[len(y) :]
    early = blocks["direct.price"][-len(records) :, :, 0]
    results, export = fit_models(blocks, y, cost)
    picked = policies(results, early)
    choices = []
    forecasts = []
    for i, rec in enumerate(records):
        for name, idx in picked.items():
            case = rec["row"]["case"]
            choices.append(
                {"case": case, "model": name, "candidate_id": sp.ALL[idx[i]]}
            )
            if name in results:
                for a, vec in zip(sp.IDS, results[name][i], strict=True):
                    check(np.isfinite(vec).all(), "nonfinite forecast")
                    forecasts.append(
                        {
                            "case": case,
                            "model": name,
                            "candidate_id": a,
                            "arrival": vec[0],
                            "search1": vec[1],
                            "terminal": vec[2],
                            "loss": vec[3] if len(vec) > 3 else "",
                            "win": vec[4] if len(vec) > 3 else "",
                        }
                    )
    files = {
        "plan.json": panel.encode(PLAN),
        "choices.tsv": panel.tsv(choices),
        "forecast.tsv": panel.tsv(forecasts),
        "fit.json": panel.encode(export),
    }
    inputs = ["manifest.json", *(key + ".json" for key in panel.MODULES)]
    seal = {
        "choices_sha256": panel.sha(files["choices.tsv"]),
        "inputs": panel.pins(run / "panel", inputs),
        "outputs": {f: panel.sha(v) for f, v in files.items()},
        "source": panel.pins(
            panel.SOURCE,
            [
                "geo_panel.py",
                "geo_predict.py",
                "temporal_operator.py",
                "survive_predict.py",
            ],
        ),
    }
    files["freeze.json"] = panel.encode(seal)
    panel.publish(run / "fresh/predict", files, verify)
    print(
        "verified" if verify else "sealed",
        len(choices),
        "choices",
        len(forecasts),
        "forecasts",
        seal["choices_sha256"],
    )


def verify_lock(run):
    folder = run / "fresh/predict"
    seal = json.loads((folder / "freeze.json").read_bytes())
    panel.require_pins(folder, seal["outputs"])
    panel.require_pins(run / "panel", seal["inputs"])
    panel.require_pins(panel.SOURCE, seal["source"])
    check(seal["choices_sha256"] == seal["outputs"]["choices.tsv"], "nomination pin")
    return folder


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("run", type=Path)
    parser.add_argument("--verify", action="store_true")
    args = parser.parse_args()
    run_lock(args.run, args.verify)
