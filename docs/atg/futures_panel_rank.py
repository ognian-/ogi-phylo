"""Fit on older subjects, first seal the paired opening order, then gate the third purchase."""

import argparse
import hashlib
from pathlib import Path
from time import process_time_ns
from unittest.mock import patch

import numpy as np

from bundles_clock_data import state
from construct_panel_donors import seal
from foundry_time_data import Physical
from frontier_actions import read, table
from futures_panel_plan import PREVIOUS, SEED, cases, data
from preserve_fit import evaluate, fit
from reach_panel_runs import pin
from response_schedule import save
from stitches_race_gate import OLD, history, quote, records, select
from stitches_race_model import prepare
from survive_predict import read_rows
from turns_race_model import load


class Extended(Physical):
    """Retain six inherited base blocks and use four-state messages for all added sites."""

    def __init__(self, c):
        super().__init__(data(c))
        self.simple = Physical(data(c))
        self.four = data(c, True)
        from functools import cache

        order = np.arange(4)[None, :]

        def vec(s):
            return np.array(["ACGT".index(x) for x in s[-4:]])

        leaves = {
            k: (vec(s)[:, None] != order).astype(np.int32)
            for k, s in self.four["leaves"].items()
        }
        ref = vec(self.four["reference"])

        @cache
        def visit(t):
            if isinstance(t, str):
                return leaves[t]
            z = sum(visit(k) for k in t)
            return np.minimum(z, z.min(axis=1, keepdims=True) + 1)

        self.extra = lambda t: int(visit(t)[np.arange(4), ref].sum())

    def price(self, t):
        return super().price(t) + self.extra(t)

    def state(self, t):
        return self.simple.state(t)


def choose(d, files):
    previous = d.parents[2] / PREVIOUS
    models, bank = load(previous)
    root = d / "panel"
    files.extend(
        [
            root / "prefix.tsv",
            root / "fees.tsv",
            root / "roster.tsv",
            previous / "race/opening.json",
        ]
    )
    fees = {r["case"]: int(r["fee"]) for r in read_rows(root / "fees.tsv")}
    initial = {r["case"]: r for r in read_rows(root / "roster.tsv")}
    calls = {(r["case"], r["arm"]): r for r in read_rows(root / "prefix.tsv")}
    features = []
    estimates = []
    forecasts = []
    decisions = []
    for c in cases(d):
        spec = initial[c]
        starts = {a: r for (k, a), r in calls.items() if k == c}
        trigger = int(spec["trigger"])
        paid = {}
        if (
            not trigger
            and len(starts) == 3
            and all(int(x["complete"]) for x in starts.values())
        ):
            g = Extended(c) if d.name == "four" else Physical(data(c))
            for a, x in starts.items():
                paid[a] = {
                    **state(x, g, files),
                    "coordinate": int(x["coordinate"]),
                    "bootstrap": int(spec["work"]),
                }
                features.append(paid[a])
        o, f, r = prepare(
            c, starts, trigger, models, bank, paid, int(spec["work"]), fees[c]
        )
        estimates += o
        forecasts += f
        decisions += r
    return {
        "features": features,
        "expenses": estimates,
        "forecasts": forecasts,
        "decisions": decisions,
    }


def gate(d, files):
    old = d.parents[2] / OLD[1][0]
    bank = history(d.parents[2] / PREVIOUS, files)
    historical = sorted(records(old, bank, files, True), key=lambda q: q["left"])
    labels = {r["case"]: int(r["net"]) for r in read_rows(old / "race/extension.tsv")}
    model = fit(
        [
            {"case": str(i // 6), "x": q["x"], "y": [labels[q["case"]]] * 3}
            for i, q in enumerate(historical)
        ]
    )

    def founder(s):
        return s.split("/")[-1]

    def physical(c):
        return Extended(c) if d.name == "four" else Physical(data(c))

    with (
        patch("stitches_race_gate.ft.data", founder),
        patch("stitches_race_gate.Physical", physical),
    ):
        fresh = list(records(d, bank, files, False))
    if fresh:
        predictions = evaluate(model, [q.pop("x") for q in fresh])
    starts = {(r["case"], r["arm"]): r for r in read_rows(d / "panel/prefix.tsv")}
    for i, r in enumerate(fresh):
        base = float(predictions["linear"][i, 0])
        r["pred_linear"] = base
        for model_name, name in [("residual", "residual"), ("shuffle", "placebo")]:
            r["pred_" + name] = base + 0.25 * (
                float(predictions[model_name][i, 0]) - base
            )
        r.update({k: int(v) for k, v in select(r).items()})
        r["uniform"] = int(
            r["median"]
            and hashlib.sha256(f"{SEED}/{r['case']}".encode()).digest()[0] < 128
        )
        r["high_tail"] = int(quote(bank["tail4"], starts[r["case"], r["other"]])[1])
    return {"gate": fresh}


def run(d, phase, check):
    tic = process_time_ns()
    path = d / "panel" / ("prefix.json" if phase == "lock" else "four.json")
    pin(path)
    files = [
        path,
        Path(__file__),
        Path(__file__).with_name("stitches_race_gate.py"),
        Path(__file__).with_name("stitches_race_model.py"),
    ]
    for name, payload in (choose if phase == "lock" else gate)(d, files).items():
        file = d / "race" / (name + ".tsv")
        table(file, payload, check=check or file.exists())
        files.append(file)
    cost = d / "race" / (phase + "-cpu.json")
    if not check and not cost.exists():
        save(cost, {"ns": process_time_ns() - tic}, False)
    print(phase, read(cost), flush=True)
    seal(d / "race" / (phase + ".json"), [*files, cost], check)


if __name__ == "__main__":
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("q", type=Path)
    p.add_argument("phase", choices=["lock", "gate"])
    p.add_argument("--check", action="store_true")
    a = p.parse_args()
    run(a.q.resolve(), a.phase, a.check)
