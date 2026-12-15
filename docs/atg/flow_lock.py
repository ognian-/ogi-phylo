"""Verify predictions on the same roster before opening four-job responses."""

import argparse
import json
from pathlib import Path

import flow_controls
import flow_grid
import flow_panel
import flow_predict
import geo_panel as ep
import geometry_design
import numpy as np
from directed_geometry import check


def load(run, initial=False):
    rec, a, y = flow_panel.load(run)
    early = a["base.direct"][len(y) :, :, 0]
    info, pred, choices = flow_predict.load(run, early)
    check([r["row"]["case"] for r in rec[len(y) :]] == info["cases"], "roster mismatch")
    sources = ["fresh/predict", "controls", *["grid/" + m for m in flow_grid.MODULES]]
    pins = ep.pins(run, [s + "/freeze.json" for s in sources])
    ctrl = flow_controls.load(run)
    grid = {}
    for m in flow_grid.MODULES:
        grid.update(flow_grid.load(run, m))
    check(
        set(grid)
        == {i for i, p in enumerate(geometry_design.rows()) if p[1] != "residue"},
        "coverage",
    )
    for group in [pred, ctrl, grid]:
        for v in group.values():
            check(
                v.shape == (*early.shape, 3) and np.isfinite(v).all(),
                "invalid prediction",
            )
    seal = {
        "predictions": pins,
        "source": ep.pins(ep.SOURCE, ["flow_lock.py"]),
        "grid": len(grid),
        "models": len(pred),
        "policies": len(choices),
        "controls": len(ctrl),
        "grid_rule": "Compare unconstrained and same-price reranking under the frozen primary policy rules. All secondary comparisons exploratory.",
        "primary": flow_panel.PLAN,
    }
    if not initial:
        check(json.loads((run / "lock.json").read_bytes()) == seal, "different lock")
    return seal, info, early, pred, choices, ctrl, grid


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("run", type=Path)
    cli.add_argument("--verify", action="store_true")
    args = cli.parse_args()
    lock = ep.encode(load(args.run, True)[0])
    ep.publish(args.run, {"lock.json": lock}, args.verify)
    print(ep.sha(lock))
