"""E4. Fit an entire module of the registered grid, with prefix data alone."""

import argparse
import importlib
import json
import multiprocessing as mp
import time
from pathlib import Path

import flow_panel as panel
import flow_predict as fp
import geo_panel as ep
import geometry_design as design
import numpy as np
from directed_geometry import check

MODULES = {
    "kernel": ("response", "lift", "metric"),
    "spatial": ("sheaf", "star"),
    "witness": ("witness",),
    "special": ("flow", "zigzag"),
    "hull": ("hull",),
}
ALL = list(design.rows())
DATA = None


def clock(x, k, n):
    if k == "prefix":
        return x, 1
    if k == "current":
        return x[:, -1], None
    if k == "lags":
        return fp.series(np.concatenate((x, np.diff(x, axis=1)), axis=1)), None
    if k == "lag_svd":
        z = fp.lag_projection(fp.standardize(x, n), n)
        return fp.series(z), None
    check(k == "outcome_svd", "unknown clock")
    return fp.series(x), 1


def fit_view(label):
    mod, cache, views, d, y, plans = DATA
    start = time.process_time_ns()
    x = np.concatenate([views[v] for v in label.split("+")], -1)
    raw = mod.readouts(cache, x)
    check(
        set(raw) == {row[1:4] for row in plans if row[0] == label}, "incomplete carrier"
    )
    output = []
    for key in sorted(raw):
        z = raw[key]
        check(
            np.isfinite(z).all()
            and z.shape[:-1]
            == (d.shape[:2] if key[0] in ("flow", "zigzag") else x.shape[:3]),
            "readout shape",
        )
        z = np.round(z, 9)
        for cfg in plans:
            if cfg[:4] != (label, *key):
                continue
            u, rank = clock(z, cfg[-1], len(y))
            pred = fp.forecast(d, u, y, rank)
            # Keep each raw held readout and thresholds to grade it separately.
            current = z if z.ndim == 3 else z[:, -1]
            cut = np.quantile(current[: len(y)], [0.2, 0.4, 0.6, 0.8], axis=(0, 1))
            output.append((ALL.index(cfg), pred, current[len(y) :], cut, u.shape[-1]))
    return label, output, time.process_time_ns() - start


def inputs(run, name):
    return {
        "panel": fp.pin(run),
        "source": ep.pins(
            ep.SOURCE,
            [
                "flow_" + name + ".py",
                "flow_grid.py",
                "flow_predict.py",
                "geometry_design.py",
                "temporal_operator.py",
            ],
        ),
        "primary": ep.sha((run / "fresh/predict/freeze.json").read_bytes()),
    }


def sweep(run, name, workers, verify):
    global DATA
    records, a, y = panel.load(run)
    mod = importlib.import_module("flow_" + name)
    folders = run / "grid" / name
    n = len(y)
    views = {
        v: fp.standardize(a[k], n) / np.sqrt(a[k].shape[-1])
        for v, k in zip(design.CHANNELS, fp.VIEWS, strict=True)
    }
    plans = [p for p in ALL if p[1] in MODULES[name]]
    start = time.process_time_ns()
    cache = mod.prepare(a, n) if name == "kernel" else mod.prepare(records)
    elapsed = time.process_time_ns() - start
    DATA = (mod, cache, views, a["base.direct"], y, plans)
    labels = sorted({p[0] for p in plans})
    # Read-only inherited arrays avoid duplicating a potentially large cache.
    with mp.get_context("fork").Pool(workers) as pool:
        results = pool.map(fit_view, labels, chunksize=1)
    DATA = None
    items = sorted(row for _, group, _ in results for row in group)
    check([ALL[i] for i, *_ in items] == plans, "grid coverage")
    preds = {}
    local = {}
    rows = []
    for i, p, v, c, k in items:
        idx = str(i)
        preds[idx] = np.round(p, 9)
        if ALL[i][-1] in ("current", "prefix"):
            local[idx] = v
            local["cut" + idx] = c
        rows.append(
            {
                "index": i,
                **dict(zip(design.HEADER, ALL[i], strict=True)),
                "columns": k,
                "cases": len(p),
                "distinct": len(np.unique(p[:, :, -1])),
            }
        )
    files = {
        "index.tsv": ep.tsv(rows),
        "forecast.npz": fp.binary(**preds),
        "readouts.npz": fp.binary(**local),
    }
    info = {**inputs(run, name), "files": {k: ep.sha(v) for k, v in files.items()}}
    files["freeze.json"] = ep.encode(info)
    ep.publish(folders, files, verify)
    if not verify:
        cost = [{"views": "prepare", "cpu_ns": elapsed}] + [
            {"views": s, "cpu_ns": t} for s, _, t in results
        ]
        ep.publish(folders, {"time.tsv": ep.tsv(cost)})
    print(
        name,
        len(plans),
        "rows",
        round((elapsed + sum(t for _, _, t in results)) * 1e-9, 3),
        "cpu seconds",
        ep.sha(files["freeze.json"]),
    )


def load(run, name):
    folder = run / "grid" / name
    info = json.loads((folder / "freeze.json").read_bytes())
    check(all(info[k] == v for k, v in inputs(run, name).items()), "changed grid")
    ep.require_pins(folder, info["files"])
    with np.load(folder / "forecast.npz", allow_pickle=False) as archive:
        preds = {int(k): v for k, v in archive.items()}
    check(
        [ALL[i] for i in preds] == [p for p in ALL if p[1] in MODULES[name]],
        "missing rows",
    )
    return preds


if __name__ == "__main__":
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("run", type=Path)
    p.add_argument("module", choices=MODULES)
    p.add_argument("--workers", type=int, default=3)
    p.add_argument("--verify", action="store_true")
    args = p.parse_args()
    sweep(args.run, args.module, args.workers, args.verify)
