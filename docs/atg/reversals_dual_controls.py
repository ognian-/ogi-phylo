"""Measure how much recombining the three frozen cliques adds at fixed candidate paths."""

import json
import os
from itertools import combinations
from pathlib import Path

import numpy as np
from reversals_dual_transfer import cohort
from reversals_dual_verify import HERE, require


def hits(bits, choices, need):
    if need > len(choices):
        return False
    return any(
        all((int(bits[i]) >> j) & 1 for i, j in combinations(v, 2))
        for v in combinations(choices, need)
    )


def controls(z, branch, anchor):
    t = np.loadtxt(anchor, dtype=int)
    claims = json.loads((HERE / "reversals_dual_witness.json").read_text())
    for name in ["live", "remaining"]:
        x = cohort(branch, name)
        d = np.load(z / (name + ".npz"))
        lookup = {tuple(pair): j for j, pair in enumerate(d["pairs"].tolist())}
        choices = [[lookup[tuple(pair)] for pair in menu] for menu in claims]
        layer = np.maximum(x - t, 0).sum(axis=1)
        restricted = np.array(
            [
                [hits(row, c, int(v[542]) + 2) for c in choices]
                for row, v in zip(d["graph"], x, strict=True)
            ]
        )
        wide = d["hits"] > 0
        anyprior = restricted.any(axis=1)
        require(not np.any(anyprior & ~wide), "missing subclique")
        for label in np.unique(layer):
            chosen = layer == label
            print(
                name,
                int(label),
                chosen.sum(),
                *restricted[chosen].sum(axis=0).tolist(),
                int(anyprior[chosen].sum()),
                int(wide[chosen].sum()),
                int((wide[chosen] & ~anyprior[chosen]).sum()),
                flush=True,
            )


if __name__ == "__main__":
    controls(
        Path(os.environ["Z"]),
        Path(os.environ["J"]) / "branch",
        Path(os.environ["R"]) / "signal/site629.txt",
    )
