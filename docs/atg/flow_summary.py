"""Cross-check the declared grid and report the two different evaluation tasks."""

import argparse
import json
from pathlib import Path

import flow_grade
import flow_grid
import geo_panel as ep
import geometry_design as plan
import numpy as np
import survive_predict as sp
from directed_geometry import check


def coverage(run):
    folder = run / "modular"
    manifest = json.loads((folder / "manifest.json").read_bytes())
    ep.require_pins(folder, manifest["files"])
    check(
        manifest["source"] == ep.sha((ep.SOURCE / "flow_modular.py").read_bytes()),
        "modular code",
    )
    check(
        manifest["prefix"] == ep.sha((run / "panel/prefix.jsonl").read_bytes()),
        "modular cohort",
    )
    grades = run / "grades"
    ep.require_pins(
        grades, json.loads((grades / "manifest.json").read_bytes())["files"]
    )
    tree = sp.read_rows(grades / "grid.tsv")
    mod = sp.read_rows(folder / "grid.tsv")
    index = {tuple(r[k] for k in plan.HEADER): r for r in tree + mod}
    check(
        len(index) == len(tree) + len(mod) == len(flow_grid.ALL)
        and set(index) == set(flow_grid.ALL),
        "grid coverage",
    )
    results = []
    for i, cfg in enumerate(flow_grid.ALL):
        r = index[cfg]
        check(int(r.get("index", i)) == i, "incorrect index")
        task = "tree"
        if r["carrier"] == "residue":
            task = "transitions" if r["readout"] == "bottleneck" else "charge"
        results.append(
            {
                "index": i,
                **dict(zip(plan.HEADER, cfg, strict=True)),
                "task": task,
                "founders": manifest["test"],
                **{
                    k: r.get(k, "NA")
                    for k in [
                        "mae",
                        "tie_mae",
                        "hits",
                        "free_delta",
                        "fixed_delta",
                        "held",
                        "control",
                    ]
                },
            }
        )
    return results


def horizons(run):
    _, early, pred, choices, _, grid, _, g = flow_grade.cohort(run)
    base = choices["direct"]
    n = len(early)
    idx = np.arange(n)
    rows = []
    for k in flow_grade.STAGES:
        t = min(flow_grade.STAGES.index(k), 2)
        truth = g[k][:, : sp.H]
        direct = pred["direct"][:, :, t]
        reference = flow_grade.accuracy(early, direct, truth, direct)
        zero = flow_grade.accuracy(early, np.zeros_like(direct), truth, direct)
        data = []
        for p in grid.values():
            z = p[:, :, t]
            m = flow_grade.accuracy(early, z, truth, direct)
            # All interventions use the same frozen job-two predictions even
            # when the loss evaluates a different forecast horizon.
            free = flow_grade.fp.choose(p[:, :, -1])
            fixed = flow_grade.fp.tie(base, early, p[:, :, -1])
            data.append(
                [
                    m["mae"],
                    m["tie_mae"],
                    m["hits"],
                    int((g[k][idx, free] - g[k][idx, base]).sum()),
                    int((g[k][idx, fixed] - g[k][idx, base]).sum()),
                ]
            )
        z = np.array(data)
        rows.append(
            {
                "stage": k,
                "direct_mae": reference["mae"],
                "zero_mae": zero["mae"],
                "lower_mae": int((z[:, 0] < reference["mae"]).sum()),
                "direct_pair_mae": reference["tie_mae"],
                "zero_pair_mae": zero["tie_mae"],
                "lower_pair_mae": int((z[:, 1] < reference["tie_mae"]).sum()),
                "direct_hits": reference["hits"],
                "discordant": reference["discordant"],
                "higher_hits": int((z[:, 2] > reference["hits"]).sum()),
                "free_ahead": int((z[:, 3] > 0).sum()),
                "fixed_ahead": int((z[:, 4] > 0).sum()),
                "direct_saving": int(g[k][idx, base].sum()),
            }
        )
    return rows


def main():
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("run", type=Path)
    cli.add_argument("--verify", action="store_true")
    args = cli.parse_args()
    files = {
        "coverage.tsv": ep.tsv(coverage(args.run)),
        "horizons.tsv": ep.tsv(horizons(args.run)),
    }
    ep.publish(args.run / "summary", files, args.verify)
    print(files["horizons.tsv"].decode())


if __name__ == "__main__":
    main()
