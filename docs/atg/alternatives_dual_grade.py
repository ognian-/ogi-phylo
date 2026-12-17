"""Grade fixed policies against exact, unchanged d10 integer panels."""

import argparse
import json
import time
from pathlib import Path

import numpy as np
from alternatives_dual import POLICIES, save
from alternatives_dual_data import HERE, load, p0
from alternatives_dual_menu import combine, gaps, menu, read
from construct_records_bank import decode, wire
from foundry_face import digest, require


def inputs(root, folder):
    b = load(folder)
    path = root / HERE / "branch"
    pts = [p0(root)]
    for d in [1, 2]:
        pts.append(np.vstack([np.load(folder / f"edit-{j}-{d}.npy") for j in [0, 1]]))
    arr = np.vstack(pts)
    require(len(np.unique(arr, axis=0)) == len(arr), "duplicate edit")
    pp = decode((path / "pair0.points").read_bytes(), b"POINTS2")
    require(
        np.array_equal(pp[:2], pts[0])
        and all(any(np.array_equal(x, p) for x in pts[1]) for p in pp[2:]),
        "branch panel mapping",
    )
    for key in ["far0", "portal", "latch"]:
        pts.append(decode((path / (key + ".point")).read_bytes(), b"POINTS2"))
    allp = np.vstack(pts)
    require(len(np.unique(allp, axis=0)) == len(allp), "duplicate test vector")
    for k in range(0, len(allp), 32):
        require(np.all(b.verify(allp[k : k + 32]) == 625), "unverified witness")
    return allp, np.cumsum([len(x) for x in pts]), pp


def freeze(folder):
    cert = json.loads((folder / "freeze.json").read_text())
    for name, pin in cert["files"].items():
        require(digest(folder / name) == pin, "changed menu")
    return digest(folder / "freeze.json")


def score(m, pts, cuts):
    keys = list(m.items())
    bad = np.zeros(len(pts), np.int64)
    useful = 0
    for i in range(0, len(keys), 2048):
        hit = gaps(dict(keys[i : i + 2048]), pts) > 0
        useful += int(np.sum(hit.any(axis=1)))
        bad += hit.sum(axis=0)
    return {
        "rows": len(m),
        "active": useful,
        "live": [int((t == 0).sum()) for t in np.split(bad, cuts[:-1])],
        "miss": bad.tolist(),
    }


def run(root, folder):
    t = time.process_time()
    pin = freeze(folder)
    pts, cuts, panel = inputs(root, folder)
    np.save(folder / "checked.npy", pts)
    for i in range(0, len(pts), 64):
        (folder / f"all-{i // 64}.points").write_bytes(wire(pts[i : i + 64]))
    print("panels", cuts.tolist(), time.process_time() - t, flush=True)
    stats = {
        "pin": pin,
        "cuts": cuts.tolist(),
        "time_points": time.process_time() - t,
        "comparisons": {},
    }
    retain = {
        k: menu(v) for k, v in json.loads((folder / "orders.json").read_text()).items()
    }
    growth = {k: read(folder / (k + "-offers.json")) for k in POLICIES}
    variants = {
        "union": combine(growth.values()),
        "seed": read(folder / "seed-hits.json"),
        "nominees": read(folder / "union.json"),
    }
    for k in POLICIES:
        variants["grow_" + k] = growth[k]
        for n in [1, 2, 4, 8, 16, 32, 64]:
            variants[k + "_" + str(n)] = dict(list(retain[k].items())[:n])
    for key, m in variants.items():
        w = score(m, pts, cuts)
        extra = score(m, panel[2:], np.array([len(panel) - 2]))
        w["live14"] = extra["live"][0]
        if len(m) >= 64 or key in ("seed", "union"):
            print(
                key,
                w["rows"],
                w["active"],
                w["live"],
                w["live14"],
                round(time.process_time() - t, 3),
                flush=True,
            )
        stats["comparisons"][key] = w
    stats["cpu"] = time.process_time() - t
    save(folder / "grade.json", stats)


if __name__ == "__main__":
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("folder", type=Path)
    p.add_argument("--root", type=Path, default=Path("../ogi-phylo-results"))
    a = p.parse_args()
    run(a.root, a.folder)
