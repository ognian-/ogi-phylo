"""Realize bounded changes on a union of signed focal sites or rule out a graph."""

import argparse
import ctypes
import json
from pathlib import Path

import numpy as np
from construct_records import require
from construct_records_bank import decode
from stitches_growth_cuts import color, completions, edges, parts, words


def match(lib, vertices, links, limits):
    require(
        0 < len(limits) <= 32 and np.min(limits) >= 0 and len(vertices) <= 302, "shape"
    )
    labels = {w: j for j, w in enumerate(vertices)}
    packed = np.ascontiguousarray(
        [(labels[u], labels[v], c) for u, v, c in links], dtype=np.int32
    )
    weights = np.zeros(32, dtype=np.int32)
    weights[: len(limits)] = limits
    choice = np.zeros(len(links), np.int32)
    fail = np.zeros(1, np.uint32)
    I, P = ctypes.c_int, ctypes.c_void_p
    fn = ctypes.CDLL(str(lib.resolve())).check_graph
    fn.argtypes = [I, P, I, P, P, P]
    fn.restype = I
    ok = fn(
        len(vertices),
        packed.ctypes.data,
        len(links),
        weights.ctypes.data,
        choice.ctypes.data,
        fail.ctypes.data,
    )
    require(ok, "matroid intersection")
    mask = int(fail[0])
    if mask:
        need = len(parts(vertices, links, mask)) - 1
        require(
            need > sum(int(c) for i, c in enumerate(limits) if (mask >> i) & 1),
            "nonviolating separator",
        )
        return False, mask
    tree = [links[i] for i in np.flatnonzero(choice)]
    used = np.bincount([c for u, v, c in tree], minlength=len(limits))
    require(
        len(tree) == len(vertices) - 1
        and len(parts(vertices, tree)) == 1
        and np.all(used <= limits),
        "materialized graph",
    )
    return True, tree


def solve(lib, obs, limits):
    g = edges(obs)
    if len(parts(obs, g)) == 1:
        graphs = [(obs, g)]
    elif sum(limits) >= len(obs):
        graphs = completions(obs, len(limits), 1)
    else:
        graphs = []
    attempts = []
    for nodes, ed in graphs:
        ok, value = match(lib, nodes, ed, limits)
        if ok:
            require(
                set(obs) <= set(nodes) and all(color(u, v) == c for u, v, c in value),
                "materialized labels",
            )
            return {
                "feasible": True,
                "nodes": nodes,
                "tree": value,
                "usage": np.bincount(
                    [c for _, _, c in value], minlength=len(limits)
                ).tolist(),
            }
        attempts.append([sorted(set(nodes) - set(obs)), value])
    return {
        "feasible": False,
        "obstructions": attempts,
        "complete": sum(limits) < len(obs)
        or (sum(limits) == len(obs) and len(parts(obs, g)) > 1),
    }


def run(a):
    raw = np.load(a.raw)["raw"]
    floors = np.array([len(set(row)) - 1 for row in raw])
    x = decode(a.panel.read_bytes(), b"POINTS2")[:, :667]
    reference = np.loadtxt(a.owner, dtype=np.int64)
    sign = x - reference
    axes = np.flatnonzero((sign.min(axis=0) > 0) | (sign.max(axis=0) < 0))
    limits = x[:, axes] + floors[axes]
    unique, counts = np.unique(limits, axis=0, return_counts=True)
    require(len(x) == 60 and len(axes) == 10 and np.all(limits >= 0), "signed panel")
    obs = words(raw, axes)
    out = []
    for key, cap in [
        ("owner", reference[axes] + floors[axes]),
        ("meet", limits.min(axis=0)),
        ("common", np.minimum(reference[axes] + floors[axes], limits.min(axis=0))),
        *[(f"bucket-{i}", v) for i, v in enumerate(unique)],
    ]:
        result = solve(a.lib, obs, cap)
        out.append({"id": key, "limits": cap.tolist(), **result})
        print(key, cap.tolist(), result["feasible"], result.get("usage"), flush=True)
    dst = {
        "sites": axes.tolist(),
        "observed": obs,
        "counts": counts.tolist(),
        "runs": out,
    }
    a.out.write_text(json.dumps(dst))


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    for name in ["raw", "panel", "owner", "lib", "out"]:
        cli.add_argument(name, type=Path)
    run(cli.parse_args())
