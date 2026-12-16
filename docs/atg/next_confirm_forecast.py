"""Confirm the original packed quartet path on a disjoint, unobserved menu."""

import argparse
import json
from concurrent.futures import ProcessPoolExecutor
from pathlib import Path

import numpy as np

import flow_predict
import frontier_trials as ft
import geo_panel as ep
import next_paid as f
import next_paid_menu as data
import next_paid_probe as probe
import survive_predict as sp
from directed_geometry import check

TEST = (7719311, 64)
SOURCES = sorted(
    set(
        [
            "next_confirm_forecast.py",
            "next_paid_grade.py",
            "diverge_grade.py",
            *data.SOURCES,
            *probe.SOURCES,
            *f.SOURCES,
        ]
    )
)
PLAN = {
    "cohort": "All 64 new founders, seed 7719311. No fresh native reads. Keep original depth-zero two-release quartet predictor unchanged, including misses.",
    "comparison": "Original quartet vs original direct physical word model, trained only on original 80. Pure-law and other contrasts secondary.",
    "primary": [
        "Paid gain increment MSE relative to hold over 11 offers",
        "Strict reversal Brier over 66 pairs",
        "Verified terminal sum buying the two distinct branches minimizing expected minimum under the same donor.",
    ],
    "intervals": "5000 paired whole-founder bootstrap samples, seed 491635. Conservative 99 1/6 percent intervals as in the original stage. Positive savings favor quartet.",
    "policy": f.PLAN["policy"],
    "diagnostics": "Retain every miss. Check observed donor alignment after lock and report conditional job 6 and 8 price errors separately. Also report single price, gain and pair MSE, and work.",
}


def run(q, verify):
    source = q / "fresh/physical"
    manifest = (source / "test.jsonl").read_bytes()
    seed, n = TEST
    old = q.parent / "paid"
    past, _ = f.read(q.parent)
    for name in ("freeze.json", "quartet/freeze.json"):
        ep.require_pins(ep.SOURCE, json.loads((old / name).read_bytes())["sources"])
    previous = [
        r for k in ("history", "held") for r in sp.read_rows(old / k / "cases.tsv")
    ]
    with ProcessPoolExecutor(2) as pool:
        out = list(
            pool.map(
                data.measure,
                [
                    (source, seed, json.loads(line), False)
                    for line in manifest.splitlines()
                ],
            )
        )
    cases = [r[0] for r in out]
    check([r["case"] for r in cases] == [f"test-{i:03}" for i in range(n)], "cohort")
    check(
        all(
            len({r[k] for r in previous + cases}) == len(previous) + n
            for k in ("uid", "obs", "prefix_key")
        ),
        "repeat",
    )
    held = {
        k: np.stack([r[i] for r in out])
        for i, k in enumerate(("weights", "codes", "path"), 1)
    }
    bank = [
        f.rows(*item)
        for panel in [past, held]
        for item in zip(panel["weights"], panel["codes"], panel["path"], strict=True)
    ]
    prices = f.evaluate(bank, held, past)
    values = np.stack(
        [
            probe.evaluate(ft.data(f"literal-{seed}/{r['case']}"), held["codes"][i])
            for i, r in enumerate(cases)
        ]
    )
    check(
        np.array_equal(values[:, :, :, 0], held["path"][:, :, :, 4]),
        "binary pure score",
    )
    path = prices["law_path"].copy()
    path[:, :, :, 3:] = values[:, :, :, 1:3]
    begin = path[:, :, :, 2]
    end = path[:, :, :, 4]
    i, j = f.I, f.J
    flips = (begin[:, :, i] - begin[:, :, j]) * (end[:, :, i] - end[:, :, j]) < 0
    files = {
        "held/cases.tsv": ep.tsv(cases),
        "prices.npz": flow_predict.binary(**prices),
        "choices.tsv": ep.tsv(f.choices(prices)),
        "quartet/prices.npz": flow_predict.binary(
            quartet=end,
            quartet_path=path,
            quartet_flip=flips.astype(float),
            alternatives=values[:, :, :, 3:],
            weights=held["weights"],
            codes=held["codes"],
        ),
    }
    lock = {
        "actions": sp.ALL,
        "plan": PLAN,
        "methods": [*f.METHODS, "quartet"],
        "seed": seed,
        "manifest": ep.sha(manifest),
        "sources": ep.pins(ep.SOURCE, SOURCES),
        "prior": ep.pins(
            old,
            [
                "freeze.json",
                "quartet/freeze.json",
                "history/manifest.json",
                "history/features.npz",
                "held/cases.tsv",
            ],
        ),
        "files": {k: ep.sha(v) for k, v in files.items()},
    }
    files["freeze.json"] = ep.encode(lock)
    ep.publish(q / "paid", files, verify)
    print(ep.sha(files["freeze.json"]))


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("q", type=Path)
    cli.add_argument("--verify", action="store_true")
    args = cli.parse_args()
    run(args.q.resolve(), args.verify)
