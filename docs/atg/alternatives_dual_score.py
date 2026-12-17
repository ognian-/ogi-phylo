"""Price novel generations on replacement assignments checked by the branch search."""

import argparse
import time
from pathlib import Path

import numpy as np
from alternatives_dual import POLICIES, incidence, query, save
from alternatives_dual_data import HERE
from alternatives_dual_menu import combine, gaps, read
from alternatives_dual_network import live
from construct_records_bank import decode
from foundry_face import digest, require


def run(root, folder):
    t = time.process_time()
    w = root / HERE
    seed, _x = live(root, folder)
    paths = [
        w / "branch" / ("net" + suffix + ".points") for suffix in ["", ".1", ".2", ".3"]
    ]
    net = np.vstack([decode(f.read_bytes(), b"POINTS2") for f in paths])
    require(
        len(net) == 195 and len(np.unique(net[:, :667], axis=0)) == 195, "branch panel"
    )
    latest = np.vstack(
        [
            decode((w / "branch" / (k + ".point")).read_bytes(), b"POINTS2")
            for k in ["pfocus5", "psignal", "pjoint"]
        ]
    )
    raw = np.load(folder / "state.npz")["raw"]
    out = {"panels": {p.name: digest(p) for p in paths}, "families": {}}
    focus = combine(read(q) for q in sorted((w / "growth").glob("focus*-offers.json")))
    m = {
        k: combine(read(f) for f in sorted(folder.glob("shift-*-" + k + ".json")))
        for k in POLICIES
    }
    m["all"] = read(folder / "shift.json")
    m["focus"] = focus
    m["joint"] = combine([focus, m["all"]])
    m["chase"] = combine(
        [
            focus,
            *[read(f) for f in sorted((w / "growth").glob("chase[0123]-offers.json"))],
        ]
    )
    m["chase+shift"] = combine([m["chase"], m["all"]])
    probe = list(m["all"])
    actual = query(
        root / "atg-active.yHXtlBEJ/parity/retest-follow/network", raw, probe, 5_000_000
    )
    require(
        np.all(
            actual[:, 2] - incidence(probe, 667) @ raw.max(axis=1)
            >= np.array(list(m["all"].values()))
        ),
        "network disagreement",
    )
    for k, item in m.items():
        if not item:
            continue
        miss = gaps(item, net) > 0
        info = {
            "rows": len(item),
            "seed": (gaps(item, seed) > 0).sum(axis=0).tolist(),
            "fresh": (gaps(item, latest) > 0).sum(axis=0).tolist(),
            "excludes": int(miss.any(axis=0).sum()),
            "profiles": len(np.unique(miss, axis=0)),
        }
        out["families"][k] = info
        print(k, info, flush=True)
    out["cpu"] = time.process_time() - t
    save(folder / "cross.json", out)


if __name__ == "__main__":
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("folder", type=Path)
    p.add_argument("--root", type=Path, default=Path("../ogi-phylo-results"))
    a = p.parse_args()
    run(a.root, a.folder)
