"""E4 replication. Select once from discovery, keep all fitting on the original 260."""

import argparse
import json
from concurrent.futures import ProcessPoolExecutor
from pathlib import Path

import flow_grid
import flow_kernel as kernel
import flow_panel as panel
import flow_predict as fp
import geo_panel as ep
import numpy as np
import survive_predict as sp
from directed_geometry import check

SEED = 7719305
SIZE = 600
INDEX = 1541
CONFIG = ("site+grammar+physical+proof", "response", "svd", "local", "lags")
PLAN = {
    "primary": "Index 1541 within the direct price stratum vs direct on checked four-job tree score. Positive means lower regret.",
    "selection": "Maximum fixed-price gain across the 1594 discovery configurations. No change of thresholds, coefficients, policy or training group.",
    "secondary": "Compare to replacing the rank-two projector with the same centered unfiltered Gram, retaining all other settings.",
    "design": "Same actions contribute exactly zero contrast. Only run distinct submitted choices when any of the three disagree.",
    "inference": "One two-sided 95% percentile interval with 4000 whole-founder resamples and seed 91282. Other contrasts descriptive.",
    "sample": "600 additional founders, fixed before running. At 3/120 decisive discovery cases, about 15 informative founders if the rate persisted.",
}
SOURCES = [
    "flow_confirm.py",
    "flow_grid.py",
    "flow_kernel.py",
    "flow_panel.py",
    "flow_predict.py",
    "flow_profiles.py",
    "geo_panel.py",
    "temporal_operator.py",
    "survive_predict.py",
]


def measure(job):
    source, row = job
    r = ep.capture((source, SEED, row))
    r["role"] = "test"
    parts = {
        name + "." + k: v
        for name in ("base", "profiles")
        for k, v in panel.measure((name, r))[1].items()
    }
    keep = {k: r[k] for k in ("uid", "obs", "prefix_key", "ref")}
    keep["literal_digest"] = ep.sha(ep.encode(r["literals"]))
    return keep, parts


def predict(a, y):
    # Recreate the registered local filter explicitly. The raw control has
    # identical dimensions, input, centering, response and clock.
    n = len(y)
    d = a["base.direct"]
    x = np.concatenate(
        [fp.standardize(a[k], n) / np.sqrt(a[k].shape[-1]) for k in fp.VIEWS], axis=-1
    )
    _, load = kernel.prepare(a, n)
    c = np.eye(sp.H) - 1 / sp.H
    g = c @ kernel.gram(x) @ c
    svd = kernel.filters(g, False)["svd"]
    pred = {"direct": fp.forecast(d, d[:, :, :0], y, 0)}
    for label, m in [("svd1541", svd), ("raw1541", g)]:
        z = kernel.responses(m, load, np.zeros_like(m))["local"]
        u, rank = flow_grid.clock(np.round(z, 9), CONFIG[-1], n)
        pred[label] = np.round(fp.forecast(d, u, y, rank), 9)
    early = d[n:, :, 0]
    base = fp.choose(pred["direct"][:, :, -1])
    choices = {k: fp.tie(base, early, v[:, :, -1]) for k, v in pred.items()}
    check(np.array_equal(choices["direct"], base), "direct tie")
    return pred, choices


def discovery(run):
    records, a, y = panel.load(run)
    check(flow_grid.ALL[INDEX] == CONFIG, "index drift")
    rows = sp.read_rows(run / "grades/grid.tsv")
    best = max(rows, key=lambda r: int(r["fixed_delta"]))
    check(int(best["index"]) == INDEX, "selection drift")
    pred, chosen = predict(a, y)
    frozen = flow_grid.load(run, "kernel")
    np.testing.assert_array_equal(pred["svd1541"], frozen[INDEX])
    check(
        ep.sha(chosen["svd1541"].astype("<i4").tobytes()) == best["fixed_digest"],
        "choice mismatch",
    )
    _, _, primary = fp.load(run, a["base.direct"][len(y) :, :, 0])
    check(np.array_equal(primary["direct"], chosen["direct"]), "control mismatch")
    return records, a, y


def freeze(run, workers, verify):
    old, a, y = discovery(run)
    base = run / "confirm"
    source = base / "physical"
    menus = (source / "test.jsonl").read_bytes()
    rows = [json.loads(line) for line in menus.splitlines()]
    cases = [r["case"] for r in rows]
    check(cases == [f"test-{i:03d}" for i in range(SIZE)], "confirm roster")
    with ProcessPoolExecutor(workers) as pool:
        parts = list(pool.map(measure, ((source, r) for r in rows), chunksize=3))
    records = [p for p, _ in parts]
    for k in ("uid", "obs", "prefix_key"):
        check(
            len({r[k] for r in old + records}) == len(old) + SIZE,
            "founder overlap " + k,
        )
    arrays = {}
    for k in parts[0][1]:
        arr = np.round(np.stack([v[k] for _, v in parts]), 8)
        arr[arr == 0] = 0
        arrays[k] = np.concatenate((a[k][: len(y)], arr), 0)
    pred, chosen = predict(arrays, y)
    choices = ep.tsv(
        [
            {"case": c, "model": m, "candidate_id": sp.ALL[v[i]]}
            for i, c in enumerate(cases)
            for m, v in chosen.items()
        ]
    )
    files = {
        "choices.tsv": choices,
        "forecast.npz": fp.binary(**pred),
        "roster.tsv": ep.tsv(records),
        "early.npz": fp.binary(early=arrays["base.direct"][len(y) :, :, 0]),
    }
    info = {
        "cases": cases,
        "seed": SEED,
        "plan": PLAN,
        "config": CONFIG,
        "choices_sha256": ep.sha(choices),
        "menu_sha256": ep.sha(menus),
        "panel": fp.pin(run),
        "sources": ep.pins(ep.SOURCE, SOURCES),
        "selection": ep.pins(run, ["grades/grid.tsv", "lock.json"]),
        "files": {k: ep.sha(v) for k, v in files.items()},
    }
    files["freeze.json"] = ep.encode(info)
    ep.publish(base / "predict", files, verify)
    sizes = [len(set(t)) for t in zip(*chosen.values(), strict=True)]
    print(
        info["choices_sha256"],
        "different founders",
        sum(k > 1 for k in sizes),
        "runs",
        sum(k for k in sizes if k > 1),
    )


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("run", type=Path)
    cli.add_argument("--workers", type=int, default=5)
    cli.add_argument("--verify", action="store_true")
    args = cli.parse_args()
    freeze(args.run, args.workers, args.verify)
