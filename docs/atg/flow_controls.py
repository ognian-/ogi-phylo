"""E4 controls and nested fits on the complete four-view representation."""

import argparse
import json
from pathlib import Path

import flow_kernel as kernel
import flow_panel as panel
import flow_predict as fp
import flow_spatial as spatial
import flow_witness as witness
import geo_panel as ep
import numpy as np
from directed_geometry import check

SOURCES = [
    "flow_controls.py",
    "flow_spatial.py",
    "flow_kernel.py",
    "flow_witness.py",
    "flow_predict.py",
]


def readouts(records, a, y):
    n = len(y)
    d = a["base.direct"]
    x = np.concatenate(
        [fp.standardize(a[k], n) / np.sqrt(a[k].shape[-1]) for k in fp.VIEWS], axis=-1
    )
    one = np.ones((*x.shape[:3], 1))
    groups = {}

    def append(block, tag=""):
        for (family, _, _), v in sorted(block.items()):
            groups.setdefault(tag + family, []).append(v)

    cache = spatial.prepare(records)
    append(kernel.readouts(kernel.prepare(a, n), x))
    append(spatial.readouts(cache, x))
    append(spatial.readouts(cache, one, skeleton=True), "skeleton.")
    append(witness.readouts(witness.prepare(records), x))
    append(witness.readouts(witness.prepare(records, flag=True), x), "clique.")
    append(witness.skeleton(witness.prepare(records, unweighted=True)), "skeleton.")
    features = {"raw": x[:, -1]}
    rng = np.random.default_rng(9523)
    for name, g in groups.items():
        z = np.round(np.concatenate(g, axis=-1), 9)[:, -1]
        features[name] = z
        if "." not in name:
            features["raw+" + name] = np.concatenate((x[:, -1], z), axis=-1)
            # Same spectrum and marginal values, wrong action within each menu.
            keys = rng.random(z.shape[:2]).argsort(1)
            features["permuted." + name] = np.take_along_axis(
                z, keys[..., None], axis=1
            )
    direct = fp.standardize(d, n)
    for key, v in [
        ("direct", direct),
        ("raw", np.concatenate([direct, x[:, -1]], axis=-1)),
    ]:
        features["quadratic." + key] = np.concatenate((v, v * v), -1)
        w = rng.standard_normal((v.shape[-1], 128)) / np.sqrt(v.shape[-1])
        features["nonlinear." + key] = np.concatenate(
            (v, np.cos(v @ w + rng.uniform(0, 2 * np.pi, 128))), axis=-1
        )
    return {k: fp.forecast(d, v, y, None) for k, v in features.items()}


def load(run):
    folder = run / "controls"
    info = json.loads((folder / "freeze.json").read_bytes())
    ep.require_pins(ep.SOURCE, info["sources"])
    ep.require_pins(folder, info["files"])
    check(info["panel"] == fp.pin(run), "panel drift")
    with np.load(folder / "forecast.npz", allow_pickle=False) as archive:
        return dict(archive)


def main():
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("run", type=Path)
    cli.add_argument("--verify", action="store_true")
    args = cli.parse_args()
    values = readouts(*panel.load(args.run))
    data = fp.binary(**values)
    meta = {
        "panel": fp.pin(args.run),
        "sources": ep.pins(ep.SOURCE, SOURCES),
        "files": {"forecast.npz": ep.sha(data)},
    }
    ep.publish(
        args.run / "controls",
        {"forecast.npz": data, "freeze.json": ep.encode(meta)},
        args.verify,
    )
    print(len(values), ep.sha(data))


if __name__ == "__main__":
    main()
