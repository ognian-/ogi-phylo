"""Confirmation driver. Use the same frozen grader with the new seed and launch record."""

import argparse
import json
from pathlib import Path
from unittest.mock import patch

import numpy as np

import diverge_grade as dg
import geo_panel as ep
import next_confirm_forecast as confirm
import next_paid as f
import next_paid_menu as data
import survive_predict as sp
from directed_geometry import check
from next_paid import I, J
from next_paid_grade import (
    MEANS,
    MODELS,
    PRIMARY,
    A,
    N,
    gain,
    metrics,
    observed,
    paired,
    reversal,
)


def load(q):
    base = q / "paid"
    frozen = (base / "freeze.json").read_bytes()
    lock = json.loads(frozen)
    check(
        lock["plan"] == confirm.PLAN
        and lock["actions"] == sp.ALL
        and lock["methods"] == list(MODELS),
        "cohort mismatch",
    )
    ep.require_pins(base, lock["files"])
    ep.require_pins(ep.SOURCE, lock["sources"])
    ep.require_pins(q.parent / "paid", lock["prior"])
    start = json.loads((q / "schedule/producer/start.json").read_bytes())
    check(start[str(base / "freeze.json")] == ep.sha(frozen), "launch pin")
    check(
        lock["manifest"] == ep.sha((q / "fresh/physical/test.jsonl").read_bytes()),
        "manifest",
    )
    out = f.base.read(base / "prices.npz")
    check(
        ep.tsv(f.choices(out)) == (base / "choices.tsv").read_bytes(), "changed choices"
    )
    quartet = f.base.read(base / "quartet/prices.npz")
    check(
        all(np.array_equal(out[k], quartet[k]) for k in ("weights", "codes")),
        "menu mismatch",
    )
    return out | quartet


def run(q, verify):
    out = load(q)
    with patch.object(data, "TEST", confirm.TEST):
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
    for r in contrasts:
        r["primary"] = int(
            r["model"] == "quartet"
            and r["control"] == "direct"
            and r["metric"] in PRIMARY
        )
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
                "schedule/producer/start.json",
                data.LEDGER,
            ],
        ),
        "source": ep.pins(
            ep.SOURCE,
            ["next_paid_confirm_grade.py", "next_paid_grade.py", "diverge_grade.py"],
        ),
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
