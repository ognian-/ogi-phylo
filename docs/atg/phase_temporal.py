"""Prefix-only depth escalation test for the native ordered quartet forecast."""

import argparse
import json
from pathlib import Path
from time import process_time
from unittest.mock import patch

import numpy as np

import flow_predict
import frontier_trials as ft
import geo_panel as ep
import next_confirm_forecast as baseline
import next_paid as f
import next_paid_depth as deeper
import next_paid_menu as data
import next_paid_quartet as tree
import survive_predict as sp
from directed_geometry import check

TEST = (7719312, 64)
HISTORY = "atg-native-adapt.VO62Qkr5"
SOURCES = sorted({*baseline.SOURCES, "next_paid_depth.py", "phase_temporal.py"})
PLAN = {
    "cohort": "All 64 new founders, 12 offers, 50 common donor scenarios, seed 7719312.",
    "comparison": "After no first paid gain, use the deeper quote with debit cap five, at most 25 active sites and both supported orientations. Otherwise retain the original two-move simulator.",
    "primary": "Conditional terminal mean absolute error across 768 action outcomes after identifying the realized donor, depth vs original. Retain all misses.",
    "secondary": "Report observed conditional errors separately for both paid moves, stalls, tied first moves and codes. Compare pre-arrival order reversal Brier, increment MSE and verified fixed-pair sum, with original baselines.",
    "policy": f.PLAN["policy"],
    "nonbinary": "Retain every case. If the four pure jobs leave an unresolved tree, forecast continued pure refinement for both quartet policies, mark the unsupported inputs and skip deeper search.",
    "intervals": "Whole-founder paired bootstrap (5000, seed 491635), 95 percent for conditional terminal MAE. Other endpoints descriptive.",
    "native": "Python prices frozen before evaluating new cohort. Compare native forecast after implementation on all hypothetical words, including alternatives and projected gain. No replacing the original after outcomes.",
}


def panel(x, codes):
    return tree.evaluate(x, codes)


def depth(x, codes, values):
    """Return the additional terminal gain, zero unless the first move stalled."""
    stalled = (values[..., 0] > 0) & (values[..., 0] == values[..., 1])
    result = np.zeros_like(codes, dtype=np.int64)
    for code in np.unique(codes[stalled]):
        result[stalled & (codes == code)] = deeper.quote(x, code)
    return result


def add_forecasts(prices, values, gains):
    unresolved = values[..., 0] < 0
    prices["nonbinary"] = unresolved
    print(
        "nonbinary scenarios",
        unresolved.sum(),
        "founders",
        unresolved.any(axis=(1, 2)).sum(),
    )
    law = prices["law_path"][unresolved]
    values[unresolved] = law[:, [2, 3, 4, 4, 4, 4, 4]]
    values[..., 6][unresolved] = 0
    check(
        np.array_equal(prices["pure"][..., 4], values[..., 0]),
        "mismatched pure price",
    )
    prices["alternatives"] = values[..., 3:]
    prices["depth_gain"] = gains
    for key in ("quartet", "depth"):
        path = prices["law_path"].copy()
        path[..., 3:] = values[..., 1:3]
        if key == "depth":
            path[..., 4] -= gains
        initial, end = path[..., 2], path[..., 4]
        i, j = f.I, f.J
        prices[key + "_path"] = path
        prices[key] = end
        flips = (initial[..., i] - initial[..., j]) * (end[..., i] - end[..., j]) < 0
        prices[key + "_flip"] = flips.astype(float)


def choices(prices):
    with patch.object(f, "METHODS", (*f.METHODS, "quartet", "depth")):
        return ep.tsv(f.choices(prices))


def run(q, verify):
    old = q.parent / HISTORY
    seed, n = TEST
    source = q / "fresh/physical"
    manifest = (source / "test.jsonl").read_bytes()
    past, _ = f.read(old)
    previous = [
        r
        for k in ("paid/history", "paid/held", "confirm/paid/held")
        for r in sp.read_rows(old / k / "cases.tsv")
    ]
    start = process_time()
    out = [
        data.measure((source, seed, json.loads(line), False))
        for line in manifest.splitlines()
    ]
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
    prefix = process_time()
    bank = [
        f.rows(*item)
        for group in [past, held]
        for item in zip(group["weights"], group["codes"], group["path"], strict=True)
    ]
    prices = f.evaluate(bank, held, past)
    models = process_time()
    x = [ft.data(f"literal-{seed}/{r['case']}") for r in cases]
    values = np.stack([panel(a, b) for a, b in zip(x, held["codes"], strict=True)])
    quartet = process_time()
    gain = np.stack(
        [depth(a, b, c) for a, b, c in zip(x, held["codes"], values, strict=True)]
    )
    add_forecasts(prices, values, gain)
    end = process_time()
    print(
        "CPU prefix, learned, ordered, fallback",
        prefix - start,
        models - prefix,
        quartet - models,
        end - quartet,
    )
    files = {
        "held/cases.tsv": ep.tsv(cases),
        "prices.npz": flow_predict.binary(**prices),
        "choices.tsv": choices(prices),
    }
    lock = {
        "actions": sp.ALL,
        "plan": PLAN,
        "methods": [*f.METHODS, "quartet", "depth"],
        "seed": seed,
        "manifest": ep.sha(manifest),
        "sources": ep.pins(ep.SOURCE, SOURCES),
        "prior": ep.pins(
            old,
            [
                "paid/freeze.json",
                "paid/history/manifest.json",
                "paid/history/features.npz",
                "paid/held/cases.tsv",
                "confirm/paid/freeze.json",
                "confirm/paid/held/cases.tsv",
            ],
        ),
        "files": {k: ep.sha(v) for k, v in files.items()},
    }
    files["freeze.json"] = ep.encode(lock)
    ep.publish(q / "temporal", files, verify)
    print("sealed", ep.sha(files["freeze.json"]), "changes", np.count_nonzero(gain))


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("archive", type=Path)
    cli.add_argument("--check", action="store_true")
    args = cli.parse_args()
    run(args.archive.resolve(), args.check)
