"""Exploratory parent by (first split, second split) unfolding."""

import argparse
from collections import defaultdict
from pathlib import Path

import geo_panel as ep
import numpy as np
from construct_spectral_grade import extract
from frontier_actions import digest, read, require
from reach_spectral import (
    GEOMETRY,
    MODELS,
    PRIOR,
    STEPS,
    choices,
    estimates,
    incidence,
    keyfile,
    menus,
    operator,
    ridge,
    vector,
)


def paired(rows, arcs, replies):
    a, z = incidence(rows, arcs)
    names = sorted({r["split"] for r in arcs})
    first = {k: j for j, k in enumerate(names)}
    parents = {r["parent"]: i for i, r in enumerate(rows)}
    continuation = defaultdict(list)
    for r in replies:
        continuation[r["parent"], r["split"]].append(
            (r["reply_split"], int(r["reply_gain"]))
        )
    triples = {}
    for r in arcs:
        i = parents[r["parent"]]
        split = r["split"]
        options = continuation.pop((r["parent"], split), [])
        require(len(options) == int(r["reply_count"]), "reply count")
        for key, gain in options or [("0", 0)]:
            col = (split, key)
            require((i, col) not in triples, "ambiguous ordered path")
            triples[i, col] = int(r["gain"]) + gain
    require(not continuation, "orphan reply")
    columns = sorted({k for i, k in triples})
    lookup = {name: j for j, name in enumerate(columns)}
    x = np.zeros((len(a), len(columns)))
    for (i, col), value in triples.items():
        x[i, lookup[col]] = value
    projection = np.zeros((len(columns), len(names)))
    for k, j in lookup.items():
        projection[j, first[k[0]]] = 1
    require(np.array_equal((x @ projection) > 0, a > 0), "bad reachability")
    result = {}
    for m, w in zip(GEOMETRY, operator(x), strict=True):
        p = ((np.maximum(w, 0) + 1e-6) * (x > 0)) @ projection
        p /= p.sum(1, keepdims=True)
        means = (z * p[:, :, None]).sum(1)
        shared = (p * (p.sum(0) - p)).sum(1) / max(1, len(a) - 1)
        spread = ((a - means[:, 0, None]) ** 2 * p).sum(1)
        result[m] = np.column_stack((means, shared, spread)).round(9).tolist()
    return result


def unfold(q, pins, prior):
    entries = menus(q, pins, prior)
    base = q / "temporal" / ("prior" if prior else "fresh")
    grouped = defaultdict(list)
    for kind in ("arcs", "replies"):
        for r in keyfile(base / (kind + ".tsv"), pins):
            grouped[r["case"], kind].append(r)
    for c, family in entries.items():
        if not family:
            continue
        views = paired(
            [v["data"] for v in family.values()],
            grouped[c, "arcs"],
            grouped[c, "replies"],
        )
        for j, r in enumerate(family.values()):
            r["features"] = {m: views[m][j] for m in GEOMETRY}
    return entries


def main(q, check):
    root = q / "spectral"
    freeze = root / "freeze.json"
    frozen = read(freeze)
    ep.require_pins(root, frozen["inputs"])
    ep.require_pins(root, frozen["files"])
    ep.require_pins(ep.SOURCE, frozen["code"])
    pins = {
        str(f): digest(f) for f in (freeze, root / "paired-plan.json", Path(__file__))
    }
    old = unfold(q, pins, True)
    entries = unfold(q, pins, False)
    links = keyfile(root / "discovery.tsv", pins)
    labels = extract(q.parent / PRIOR / "spectral/paid.tsv", ("case",))
    x = defaultdict(list)
    y = []
    for r in links:
        c = r["case"]
        d = old[c][r["parent"]]
        quote = int(r["quote"])
        label = labels[c,]
        for m in MODELS:
            x[m].append(vector(d, quote, m))
        y.append(
            [*[quote - int(label[s]) for s in STEPS[1:]], int(label["work"]) / 1e6]
        )
    beta = {m: ridge(x[m], y) for m in MODELS}
    for control in ("price", "context"):
        require(beta[control] == frozen["fits"][control], "control drift")
    forecasts = list(estimates(beta, entries))
    out = {
        "predictions.tsv": ep.tsv(forecasts),
        "decisions.tsv": ep.tsv(list(choices(entries, forecasts))),
    }
    out["manifest.json"] = ep.encode(
        {"inputs": pins, "fits": beta, "files": {k: ep.sha(v) for k, v in out.items()}}
    )
    ep.publish(root / "paired", out, check)
    print(ep.sha(out["manifest.json"]), len(forecasts))


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("archive", type=Path)
    cli.add_argument("--check", action="store_true")
    args = cli.parse_args()
    main(args.archive.resolve(), args.check)
