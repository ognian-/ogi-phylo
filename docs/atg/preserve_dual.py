"""Reproduce the d10 snapshot prices and singleton interventions."""

import argparse
import gc
import json
import time
from pathlib import Path

import numpy as np
from bundles_cap import run
from bundles_cap_closure import trace
from bundles_cap_pool import fingerprint
from bundles_cap_singles import experiment
from bundles_integer import problem
from construct_records_bank import Bank
from foundry_face import Game, require
from scipy.sparse import load_npz

PREVIOUS = "atg-bundles.I7Sm4FPE"
ROOT = "atg-preserve.NpNf9xFy"


def origin(root, label):
    archived = root / PREVIOUS / "connect"
    return (
        archived if (archived / (label + ".npz")).is_file() else root / ROOT / "growth"
    )


def get_bank(root, label):
    folder = origin(root, label)
    if label in ("q1", "cap-r0"):
        cache = root / ROOT / "branch"
        rhs = np.load(folder / (label + "-round.npz"))["B"]
        A = load_npz(cache / "bank.npz")[: len(rhs)]
        require(
            A.shape == (len(rhs), 1441)
            and np.array_equal(np.load(cache / "rhs.npy")[: len(rhs)], rhs),
            "cached coordinate order",
        )
        return Bank(667, 375, A, rhs, {})
    return problem(root / ROOT / "dual", folder / label)[0]


def prior_ids(root, parent, label, b):
    before = origin(root, parent)
    after = origin(root, label)
    paid = np.load(before / (parent + "-round.npz"))
    n = len(np.load(before / (parent + ".npz"))["B"])
    m = len(np.load(after / (label + ".npz"))["B"])
    delta = m - n
    require(delta >= 0, "parent longer than bank")
    old = np.flatnonzero(paid["y"] > 1e-9)
    active = np.sort(paid["active"][old])
    # Check every added projection in the original prefix, including
    # unpaid ingredients of old parity cuts, before shifting cut ordinals.
    prev = json.loads((before / (parent + ".json")).read_text())
    curr = json.loads((after / (label + ".json")).read_text())
    require(
        len(curr) - len(prev) == delta
        and all(a[0] == z[0] for a, z in zip(prev, curr)),
        "projection reorder",
    )
    del prev, curr
    pr = json.loads((before / (parent + "-round.json")).read_text())
    cr = json.loads((after / (label + "-round.json")).read_text())
    require(cr[: len(pr)] == pr, "parity reorder")
    remap = active + (active >= n) * delta
    require(np.all(b.rhs[remap] >= paid["B"][active]), "weaker active rows")
    return remap


def cost(root, dest, parent, label):
    t = time.process_time()
    b = get_bank(root, label)
    active = prior_ids(root, parent, label, b)
    key = parent + "-to-" + label
    folder = dest / key
    folder.mkdir(parents=True, exist_ok=False)
    g = Game(b)
    pin = fingerprint(g)
    run(g, g.index(active), folder, key, pin, time.process_time() - t)
    experiment(folder, g, key, pin)
    trace(folder, g, key, pin)
    return key


if __name__ == "__main__":
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("dest", type=Path)
    p.add_argument("runs", nargs="+")
    p.add_argument("--root", type=Path, default=Path("../ogi-phylo-results"))
    a = p.parse_args()
    for item in a.runs:
        cost(a.root, a.dest, *item.split("/"))
        gc.collect()
