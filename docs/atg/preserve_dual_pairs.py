"""Refine the three-way result using rational mixed-pair covers."""

import argparse
import json
import time
from pathlib import Path

import numpy as np
from preserve_dual_minimum import (
    GOAL,
    NEW,
    basis,
    check,
    dual,
    fit,
    get_bank,
    require,
    scaled,
    slack,
)


def trial(b, archive, dest, limit):
    t = time.process_time()
    q = json.loads(archive.read_text())
    old = np.array(q["active"])
    cuts = np.arange(NEW, len(b.rhs))
    first = slack(b, q["new"][0], np.array(q["new"][1], np.int64))[:NEW]
    idle = np.flatnonzero(first < 0)
    records = []
    for step in range(limit):
        if not len(idle):
            break
        j = int(idle[np.argmin(first[idle])])
        for batch in range(6, -1, -1):
            attempt = idle[np.argsort(first[idle])[: 2**batch]]
            if not batch:
                attempt = [j]
            use = np.r_[old, cuts, attempt]
            value, x, y = fit(b, use)
            if value <= float(GOAL) + 1e-8:
                break
        if value > float(GOAL) + 1e-8:
            needed = cuts[y[len(old) : -1] > 1e-9]
            print("tail", step, j, value, len(needed), flush=True)
            for k in np.r_[needed, np.setdiff1d(cuts, needed)]:
                use = np.r_[old, j, k]
                value, x, y = fit(b, use)
                if value > float(GOAL) + 1e-8:
                    obj = {
                        "pair": [j, int(k)],
                        "payments": basis(b, use, y),
                        "cpu": time.process_time() - t,
                    }
                    dest.write_text(json.dumps(obj) + "\n")
                    return
            raise ValueError("unresolved mixed-pair search")
        d, x = scaled(b, x)
        v = slack(b, d, x)
        require(min(v[use]) >= 0, "cover not valid")
        records.append([d, x.tolist()])
        idle = idle[v[idle] < 0]
        print("cover", step, j, d, len(idle), time.process_time() - t, flush=True)
    require(not len(idle), "cover search budget")
    dest.write_text(
        json.dumps({"cover": records, "cpu": time.process_time() - t}) + "\n"
    )


def verify(b, archive, dest):
    check(b, archive)
    q = json.loads(archive.read_text())
    keys = set(q["active"])
    p = json.loads(dest.read_text())
    if "pair" in p:
        pair = set(p["pair"])
        require(len(pair) == 2 and not pair & keys, "pair")
        val = dual(b, keys | pair, p["payments"])
        require(val > GOAL, "pair lift")
        print("exact pair", pair, val, float(val), flush=True)
    else:
        uncovered = np.ones(NEW, bool)
        for d, y in [q["new"]] + p["cover"]:
            v = slack(b, d, np.array(y, np.int64))
            require(min(v[NEW:]) >= 0 and min(v[list(keys)]) >= 0, "invalid cover")
            uncovered &= v[:NEW] < 0
        require(not uncovered.any(), "incomplete mixed-pair cover")
        print("exact cover", len(p["cover"]) + 1, "minimum three", flush=True)


if __name__ == "__main__":
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("out", type=Path)
    p.add_argument("--root", type=Path, default=Path("../ogi-phylo-results"))
    p.add_argument("--check", action="store_true")
    p.add_argument("--limit", type=int, default=100)
    a = p.parse_args()
    folder = a.out / "q1-to-cap-r0"
    b = get_bank(a.root, "cap-r0")
    archive = folder / "exact.json"
    dest = folder / "pairs.json"
    if not a.check:
        trial(b, archive, dest, a.limit)
    verify(b, archive, dest)
