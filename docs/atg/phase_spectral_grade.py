"""Measure the frozen donor downside, with a priced hold prefix as a control."""

import argparse
import json
from pathlib import Path

import numpy as np

import geo_panel as ep
import next_paid_menu as ledger
import phase_spectral as model
from directed_geometry import check


def collect(q, fresh):
    if fresh:
        lock = q / "spectral/freeze.json"
        start = json.loads((q / "schedule/producer/start.json").read_bytes())
        check(start[str(lock)] == ep.sha(lock.read_bytes()), "forecast not pinned at dispatch")
        info = json.loads(lock.read_bytes())
        check(info["plan"] == model.PLAN and info["actions"] == model.ALL,
              "changed plan or action order")
        ep.require_pins(ep.SOURCE, info["sources"])
        ep.require_pins(q / "spectral", info["files"])
        ep.require_pins(q / "temporal", info["inputs"])
        with np.load(q / "spectral/uncertainty.npz") as data:
            risk = dict(data)
        prices = q / "temporal/prices.npz"
        path = "depth_path"
    else:
        prices = q / "paid/quartet/prices.npz"
        lock = prices.with_name("freeze.json")
        if not lock.exists():
            lock = q / "paid/freeze.json"
        info = json.loads(lock.read_bytes())
        ep.require_pins(lock.parent, info["files"])
        path = "quartet_path"
    with np.load(prices) as data:
        if not fresh:
            risk = model.predict(data, path)
        weights = data["weights"]
        prefix = data[path][:, :, -1, :3]
    outcomes = ledger.label(q, 64)
    posterior = weights * (prefix == outcomes[:, None, -1, :3]).all(axis=-1)
    check((posterior.sum(axis=1) > 0).all(), "hold prefix outside model")
    posterior /= posterior.sum(axis=1, keepdims=True)
    truth = outcomes[:, :, -1]
    observed = np.maximum(0, truth - truth.min(axis=1, keepdims=True) - risk["center"])
    metrics = {}
    detail = []
    for m in model.METHODS:
        values = risk[m] / model.SCALE
        prior = np.einsum("is,isa->ia", weights, values)
        post = np.einsum("is,isa->ia", posterior, values)
        top = np.argsort(-np.round(prior, 9), axis=1, kind="stable")[:, :3]
        metrics[m] = {
            "prior_mse": np.mean((prior-observed)**2, axis=1),
            "hold_prefix_mse": np.mean((post-observed)**2, axis=1),
            "top3_mean": np.take_along_axis(observed, top, axis=1).mean(axis=1),
            "prior_mean": prior.mean(axis=1),
            "target_mean": observed.mean(axis=1),
        }
        for i in range(len(truth)):
            detail.append({"case": f"test-{i:03}", "model": m,
                           "remaining_donors": int((posterior[i] > 0).sum()),
                           **{name: round(x[i], 9) for name, x in metrics[m].items()}})
    summary = [{"model": m, **{name: round(x.mean(), 9) for name, x in measures.items()}}
               for m, measures in metrics.items()]
    rng = np.random.default_rng(7719321)
    ids = rng.integers(0, len(truth), (5000, len(truth)))
    intervals = []
    for control in ("raw", "shuffle", "direct"):
        delta = metrics[control]["prior_mse"] - metrics["spectral"]["prior_mse"]
        low, high = np.quantile(delta[ids].mean(axis=-1), [1/120, 119/120])
        intervals.append({"control": control, "mse_saving": round(delta.mean(), 9),
                          "low": round(low, 9), "high": round(high, 9)})
    files = {"rows.tsv": ep.tsv(detail), "summary.tsv": ep.tsv(summary)}
    if fresh:
        files["intervals.tsv"] = ep.tsv(intervals)
    report = {
        "actions": model.ALL,
        "inputs": ep.pins(q, [ledger.LEDGER, str(prices.relative_to(q)), str(lock.relative_to(q))]),
        "source": ep.pins(ep.SOURCE, ["phase_spectral.py", "phase_spectral_grade.py",
                                      "next_paid_menu.py", "geo_panel.py"]),
        "scope": path,
        "files": {k: ep.sha(v) for k, v in files.items()},
    }
    files["report.json"] = ep.encode(report)
    return files


def run(q, history, verify):
    old = q.parent / "atg-native-adapt.VO62Qkr5"
    inputs = [(old, "7719310"), (old / "confirm", "7719311")] if history else [(q, "7719312")]
    for panel, name in inputs:
        files = collect(panel, not history)
        ep.publish(q / "spectral" / name, files, verify)
        print(name, files["summary.tsv"].decode(), files.get("intervals.tsv", b"").decode())


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("archive", type=Path)
    cli.add_argument("--history", action="store_true")
    cli.add_argument("--check", action="store_true")
    args = cli.parse_args()
    run(args.archive.resolve(), args.history, args.check)
