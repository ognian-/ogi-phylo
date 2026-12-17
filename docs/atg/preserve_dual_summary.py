"""Reconstruct the comparison, check rational witnesses and score six adversaries."""

import argparse
import gc
import json
import time
from pathlib import Path

import numpy as np
from bundles_cap_summary import row
from bundles_integer import problem, terms
from construct_records_bank import decode
from foundry_face import digest, require
from preserve_dual import ROOT, get_bank, origin
from preserve_dual_pairs import verify


def count_misses(b, points, menu):
    miss = b.evaluate(points) < 0
    return {
        name: {"size": len(ids), "excluded": miss[sorted(ids)].sum(axis=0).tolist()}
        for name, ids in menu.items()
    }


def run(root, folder):
    t = time.process_time()
    W = root / ROOT
    cap = origin(root, "cap-r0") / "cap-r0"
    src = W / "branch" / "cap-r0.points"
    pts = decode(src.read_bytes(), b"POINTS2")
    b = problem(W / "dual", cap)[0]
    cache = get_bank(root, "cap-r0")
    require(
        (b.rows - cache.rows).nnz == 0 and np.array_equal(b.rhs, cache.rhs),
        "stale advisory cache",
    )
    require(len(pts) == 6 and np.all(b.verify(pts) == 624), "survivors")
    trial = folder / "q1-to-cap-r0"
    verify(b, trial / "exact.json", trial / "pairs.json")
    pool = json.loads((trial / "singles.json").read_text())["pool"]
    pair = json.loads((trial / "pairs.json").read_text())["pair"]
    require(not set(pair) & set(pool), "overlap")
    out = {"point_digest": digest(src), "pair": pair, "runs": []}
    for path in sorted(folder.glob("*-to-*")):
        snap = row(folder, path.name)
        s = json.loads((path / "closure.json").read_text())
        snap["after_first_batch"] = sum(len(p["picks"]) for p in s[:1])
        snap["admitted"] = sum(len(p["picks"]) for p in s)
        snap["active"] = len(np.load(path / "start.npz")["active"])
        snap["dormant"] = json.loads((path / "pricing.json").read_text())["pool"]
        out["runs"].append(snap)
    del b, cache
    gc.collect()
    b = get_bank(root, "u6")
    trial = folder / "cap-r0-to-u6"
    p = json.loads((trial / "pricing.json").read_text())["probes"]
    s = json.loads((trial / "singles.json").read_text())
    menu = {
        "initial": np.load(trial / "start.npz")["active"],
        "direct": s["direct"],
        "residual": s["residual"],
        "old": p[1]["new"],
        "backoff": p[-1]["new"],
        "hard": p[0]["new"],
        "bank": range(len(b.rhs)),
    }
    for name in ["uniform", "share", "reverse", "mix"]:
        menu["tree_" + name] = terms(
            json.loads((folder / "u6-shared" / (name + ".json")).read_text())
        )
    out["misses"] = count_misses(b, pts, menu)
    out["cpu"] = time.process_time() - t
    (folder / "summary.json").write_text(json.dumps(out, indent=2) + "\n")
    print(out["misses"], flush=True)


if __name__ == "__main__":
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("folder", type=Path)
    p.add_argument("--root", type=Path, default=Path("../ogi-phylo-results"))
    a = p.parse_args()
    run(a.root, a.folder)
