"""Audit archive identities, positive physical controls and exclusion routes."""

import ctypes
import json
from argparse import ArgumentParser
from collections import Counter
from pathlib import Path

import numpy as np
from cursors_signal import Forest
from horizons_signal_anchors import record
from horizons_signal_backbone import hierarchy
from horizons_signal_closure import kernel, price
from horizons_signal_setup import BEFORE, IDS, sources
from repairs_signal import forest, require
from reversals_growth_paths import prepare, probe
from stitches_signal import PREVIOUS


def positive(root):
    d = root / "signal"
    entries = json.loads((d / "anchors.json").read_text())
    raw, _base, _prices, keys = sources(root)
    m, w = prepare(keys, raw)
    anchors = [("original", None)] + [(r["name"], root / r["witness"]) for r in entries]
    fees = []
    library = kernel(d / "soft.so")
    for name, p in anchors:
        g = (
            forest(root.parent / PREVIOUS, "d10", True)
            if p is None
            else Forest(p.parent)
        )
        x = record(g)
        require(int(x.sum()) == g.literal == g.start, "literal")
        masks = [g.tax[node] << 1 for node in g.nodes(g.witness)]
        t = hierarchy(masks, g.n + 1)
        require(np.array_equal(price(library, t, raw), x), "reference or order")
        fees.append(x)
    costs = np.array(fees, dtype=np.int32)
    dna = np.ascontiguousarray(raw, dtype=np.int32)
    labels, _ = probe(
        root.parent / BEFORE / "growth/paths.so", m, w, costs, [[0, 1]], raw, True
    )
    check = np.zeros((len(fees), 7), np.int32)
    lib = ctypes.CDLL(str(d / "gate.so")).screen
    lib.argtypes = [ctypes.c_void_p] * 3 + [ctypes.c_int, ctypes.c_void_p]
    lib.restype = ctypes.c_int
    require(
        lib(
            labels.ctypes.data,
            costs.ctypes.data,
            dna.ctypes.data,
            len(costs),
            check.ctypes.data,
        )
        and not check[:, 0].any(),
        "positive gate",
    )
    require(
        len(entries) == 10 and len({tuple(a) for a in fees if a.sum() == 629}) == 8,
        "distinct physical labels",
    )
    print("controls", len(fees), check[:, 2].sum(), "positive gate sites", flush=True)


def grade(root):
    d = root / "signal"
    stats = {}
    for tag, n in [
        ("prior", len(IDS)),
        ("search", 4),
        ("exception", 1),
        ("other", 15),
        ("test", 64),
        ("e5", 64),
    ]:
        results = []
        for i in range(n):
            idx = str(IDS[i]) if tag == "prior" else f"{tag}-{i}"
            record = json.loads((d / f"{idx}.sol.json").read_text())
            status = record["status"]
            if status == "unsat":
                menus = json.loads((d / f"{idx}.menus.json").read_text())
                status = "empty" if any(not x for x in menus.values()) else "laminar"
            elif status == "sat":
                rc = json.loads((d / f"{idx}.closed.json").read_text())
                require(rc["status"] == "unsat", "incomplete")
                status = "fan"
            require(status in ("cut", "empty", "regions", "laminar", "fan"), "leftover")
            results.append(status)
        stats[tag] = dict(Counter(results))
    print("routes", stats, flush=True)
    radii = json.loads((d / "radius.json").read_text())
    counts = Counter(
        min(rec[t][1] for rec in radii.values()) for t in radii["original"]
    )
    require(
        len(radii) == 8 and sum(counts.values()) == 162 and min(counts) >= 2, "coverage"
    )
    print("cuts", counts, flush=True)
    Q = json.loads((d / "chart.json").read_text())
    require(all(r["price"] == 629 for r in Q), "chart")
    print("chart", Q[-1], flush=True)


if __name__ == "__main__":
    cli = ArgumentParser()
    cli.add_argument("root", type=Path)
    a = cli.parse_args()
    grade(a.root)
    positive(a.root)
