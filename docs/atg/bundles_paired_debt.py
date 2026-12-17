"""Measure failures of additive and low-order label-debt surrogates on the same antichains."""

import argparse
import json
from pathlib import Path

import numpy as np

from bundles_paired import SEED, ft, read_rows, require, table
from bundles_paired_cuts import Pair, rotate, template
from bundles_paired_live import verify_pins
from construct_panel_donors import seal


def transform(x, sign):
    """Subset zeta for +1 and Möbius for -1 on arrays indexed by bit mask."""
    y = np.array(x, copy=True)
    require(sign in [-1, 1] and y.size and not y.size & (y.size - 1), "invalid cube")
    stride = 1
    while stride < y.size:
        rows = y.reshape(-1, 2, stride)
        rows[:, 1, :] += sign * rows[:, 0, :]
        stride *= 2
    return y


def interactions(debt, targets):
    masks = np.arange(len(debt))
    degree = np.array([int(m).bit_count() for m in masks])
    coeff = transform(debt, -1)
    require(np.array_equal(transform(coeff, 1), debt), "inversion")
    n = int(degree.max())
    rows = []
    for order in range(n + 1):
        reconstruction = transform(np.where(degree <= order, coeff, 0), 1)
        pick = min(targets, key=lambda k: (reconstruction[k], degree[k], k))
        observed = debt[targets]
        estimated = reconstruction[targets]
        rows.append(
            {
                "degree": order,
                "terms": int((degree <= order).sum()),
                "nonzero": int(np.count_nonzero(coeff[degree == order])),
                "order_mass": int(np.abs(coeff[degree == order]).sum()),
                "mask": pick,
                "price": int(debt[pick]),
                "estimate": int(reconstruction[pick]),
                "excess": int(debt[pick] - observed.min()),
                "under": int((estimated < observed).sum()),
                "over": int((estimated > observed).sum()),
                "false_free": int(((estimated <= 0) & (observed > 0)).sum()),
                "max_error": int(np.abs(estimated - observed).max()),
            }
        )
    return rows


def run(archive, check):
    root = archive / "paired"
    base = root / "cuts"
    verify_pins(base / "lock.json")
    labels = {
        r["case"]: r for r in read_rows(root / "labels.tsv") if r["method"] == "shared"
    }
    records = []
    for cut in read_rows(base / "antichains.tsv"):
        c = cut["case"]
        r = labels[c]
        x = rotate(
            ft.data(f"literal-{SEED}/{c}"), int(r["orientation"]), int(r["anchor"])
        )
        pair = Pair(x, template(json.loads(r["scaffold"])))
        debt = pair.solve(np.arange(512)) - pair.free
        masks = list(map(int, cut["masks"].split(",")))
        data = interactions(debt, masks)
        require(
            data[-1]["mask"] == int(cut["witness_mask"])
            and data[-1]["price"] == int(cut["debt"]),
            "trace",
        )
        records.extend({"case": c, "candidates": len(masks), **row} for row in data)
    output = base / "interactions.tsv"
    table(output, records, check=check or output.exists())
    seal(
        base / "interactions.json",
        [Path(__file__).resolve(), base / "lock.json", output],
        check,
    )


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("archive", type=Path)
    cli.add_argument("--check", action="store_true")
    args = cli.parse_args()
    run(args.archive.resolve(), args.check)
