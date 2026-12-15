"""Exploratory checks of the locked forecasts. Never refit on the new outcomes."""

import argparse
import json
from pathlib import Path

import geo_grade as report
import geo_panel as ep
import geo_predict as predict
import numpy as np
import survive_predict as sp
from directed_geometry import check


def ratio(a, b):
    return float(a.sum() / b.sum()) if b.sum() else np.nan


def score_change(value, count, draw):
    # Cluster bootstrap on a ratio. Whole founders with no relevant offers
    # still occur in the draw. A draw with no eligible pair is undefined.
    denominator = count[draw].sum(1)
    ok = denominator > 0
    sample = value[draw].sum(1)[ok] / denominator[ok]
    if not len(sample):
        return {"effect": "", "low": "", "high": "", "draws": 0}
    lower, upper = np.quantile(sample, [0.025, 0.975])
    return {
        "effect": round(ratio(value, count), 6),
        "low": round(float(lower), 6),
        "high": round(float(upper), 6),
        "draws": int(ok.sum()),
    }


def ordering(p, early, truth, draw):
    i, j = np.triu_indices(early.shape[1], 1)
    strict = early[:, i] > 0
    direction = np.sign(truth[:, i] - truth[:, j])
    eligible = (early[:, i] == early[:, j]) & (direction != 0)
    for name, pred in p.items():
        score = pred["terminal"]
        signs = np.sign(score[:, i] - score[:, j])
        for kind, mask in (
            ("tied", eligible),
            ("positive", eligible & strict),
            ("flat", eligible & ~strict),
        ):
            counts = mask.sum(1)
            hit = (mask * (1 + signs * direction) / 2).sum(1)
            ok = counts > 0
            yield {
                "model": name,
                "subset": kind,
                "pairs": int(counts.sum()),
                "founders": int(ok.sum()),
                "hits": hit.sum(),
                "macro": round(float((hit[ok] / counts[ok]).mean()), 6)
                if ok.any()
                else "",
                **score_change(hit - 0.5 * counts, counts, draw),
            }


def errors(p, early, outcomes, bank, draw):
    # Compare against both a fitted and an untrained response.
    benchmarks = [
        ("arrival_only", "direct"),
        ("arrival_only", "immediate"),
        ("opportunity", "direct"),
        ("combined", "direct"),
        ("combined", "immediate"),
        ("shared", "local"),
        ("sheaf", "raw"),
        ("heat", "shuffle"),
        ("residual_1", "residual_0"),
    ]
    for stage, y in outcomes.items():
        key = stage if stage in ("arrival", "search1") else "terminal"
        f = {m: r[key] for m, r in p.items()}
        f.update(carry=early, probe=bank[:, :, :2].mean(2))
        tests = benchmarks + [("probe", "carry")] if stage == "arrival" else benchmarks
        for challenger, base in tests:
            for kind, mask in (
                ("all", early >= 0),
                ("strict", early > 0),
                ("flat", early == 0),
            ):
                n = mask.sum(1)
                a = (np.abs(y - f[challenger]) * mask).sum(1)
                b = (np.abs(y - f[base]) * mask).sum(1)
                yield {
                    "stage": stage,
                    "subset": kind,
                    "challenger": challenger,
                    "base": base,
                    "challenger_mae": round(ratio(a, n), 6),
                    "base_mae": round(ratio(b, n), 6),
                    **score_change(b - a, n, draw),
                }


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
    p = report.predictions(folder, cases)
    table = run / "fresh/actions/held.tsv"
    manifest = json.loads((table.parent / "held/SUMMARY.json").read_bytes())
    check(
        ep.sha(table.read_bytes()) == manifest["table"]
        and ep.sha((folder / "choices.tsv").read_bytes()) == manifest["choices"],
        "action table",
    )
    d = report.endpoints(sp.read_rows(table), cases, early)
    y = {
        k: d[k][:, [-1]] - d[k][:, : sp.H]
        for k in ("arrival", "search1", "search2", "search3", "literal")
    }
    draw = np.random.default_rng(550).integers(len(cases), size=(4000, len(cases)))
    probes = blocks["hull.arrival"][-len(cases) :]
    ep.publish(
        run / "diagnostics",
        {
            "errors.tsv": ep.tsv(list(errors(p, early, y, probes, draw))),
            "ordering.tsv": ep.tsv(list(ordering(p, early, y["literal"], draw))),
        },
        args.verify,
    )


if __name__ == "__main__":
    main()
