"""Exploration after the prospective lock. No fresh native reads or inputs."""

import argparse
import json
from pathlib import Path
from time import process_time

import numpy as np

import flow_predict
import frontier_trials as ft
import geo_panel as ep
import next_paid as main
import survive_predict as sp
from directed_geometry import check
from next_paid_quartet import evaluate

SOURCES = [
    "next_paid_probe.py",
    "next_paid_quartet.py",
    "next_paid.py",
    "frontier_trials.py",
    "response_intervene_bits.py",
]


def run(q, verify):
    past, held = main.read(q)
    base = q / "paid"
    rows = []
    for group, table in (("history", past), ("held", held)):
        start = process_time()
        out = []
        cases = sp.read_rows(base / group / "cases.tsv")
        for i, r in enumerate(cases):
            x = ft.data(f"literal-{r['seed']}/{r['case']}")
            codes = table["codes"][i]
            out.append(evaluate(x, codes))
        values = np.array(out)
        check(
            np.all(values[:, :, :, 0] == table["path"][:, :, :, 4]),
            "nonbinary or price mismatch",
        )
        if group == "history":
            y = past["y"][:, :, 2:]
            p = values[np.arange(len(y)), past["ix"], :, :3]
            check(np.array_equal(p, y), "training miss")
        rows.append(
            {
                "group": group,
                "founders": len(cases),
                "words": sum(len(np.unique(row)) for row in table["codes"]),
                "tie": int((values[:, :, :, 6] > 1).sum()),
                "ambiguous": int((values[:, :, :, 3] != values[:, :, :, 4]).sum()),
            }
        )
        print(group, process_time() - start)
    ep.require_pins(base, json.loads((base / "freeze.json").read_bytes())["files"])
    prices = main.base.read(base / "prices.npz")
    path = prices["law_path"].copy()
    path[:, :, :, 3:] = values[:, :, :, 1:3]
    begin = path[:, :, :, 2]
    end = path[:, :, :, 4]
    i, j = main.I, main.J
    flips = (begin[:, :, i] - begin[:, :, j]) * (end[:, :, i] - end[:, :, j]) < 0
    files = {
        "prices.npz": flow_predict.binary(
            quartet=end,
            quartet_path=path,
            quartet_flip=flips.astype(float),
            alternatives=values[:, :, :, 3:],
            weights=held["weights"],
            codes=held["codes"],
        ),
        "cases.tsv": ep.tsv(rows),
    }
    files["freeze.json"] = ep.encode(
        {
            "description": "Exploratory post-launch forecast frozen without fresh outcomes. Buy actions as in main lock. Audit both paid rungs, pure stage alignment, unresolved tie effects and strict reversals.",
            "inputs": ep.pins(base, ["freeze.json"]),
            "sources": ep.pins(ep.SOURCE, SOURCES),
            "files": {k: ep.sha(v) for k, v in files.items()},
        }
    )
    ep.publish(base / "quartet", files, verify)
    print(ep.sha(files["freeze.json"]))


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("q", type=Path)
    cli.add_argument("--verify", action="store_true")
    args = cli.parse_args()
    run(args.q.resolve(), args.verify)
