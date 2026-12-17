"""Price re-evaluated historical pairs, targeting exact surviving assignments at 626 and current slack."""

import argparse
import json
import time
from pathlib import Path

import numpy as np
from alternatives_dual import save
from construct_records_bank import Bank, decode
from cursors_branch_price import price
from cursors_dual_reprice import clean_rows, pack
from cursors_dual_search import expand
from foundry_face import require
from scipy import sparse


def load(f, tag):
    b = Bank(
        667,
        375,
        sparse.load_npz(f / "joined.csr.npz"),
        np.load(f / "joined.npz")["B"],
        {},
    )
    added = [] if tag == "joined" else json.loads((f / (tag + ".extra")).read_text())
    d = np.load(f / (tag + ".npz"))
    if added:
        terms = []
        for i, j, r, l, h, u, w in added:
            require(
                i < j
                and b.rhs[i] == l
                and b.rhs[j] == h
                and b.rows.indices[b.rows.indptr[i] : b.rows.indptr[i + 1]].tolist()
                == u
                and b.rows.indices[b.rows.indptr[j] : b.rows.indptr[j + 1]].tolist()
                == w,
                "component ordering",
            )
            terms.append((sorted(u + w), l + h + r))
        b = expand(b, terms)
    require(
        np.array_equal(d["B"], b.rhs) and np.min(b.rows @ d["x"] - b.rhs) > -1e-6,
        "resumed bank",
    )
    return b, added, d


def main(a):
    t = time.process_time()
    f = a.folder
    raw = np.load(f / "base.npz")["raw"]
    b, new, d = load(f, a.start)
    n = json.loads((f / "joined.info").read_text())["prior"]
    ids = clean_rows(b, n)
    x, active, y = d["x"], d["active"], d["y"]
    records = []
    seed_count = len(new)
    history = {(row[0], row[1]) for row in new}
    for l, r, *_ in json.loads((f.parent / "branch/rows-proof.json").read_text()):
        history.add(tuple(sorted((l, r))))
    pts = np.vstack([decode(path.read_bytes(), b"POINTS2") for path in a.points])
    require(len(pts) <= 61 and np.all(b.objective(pts) == 626), "target")
    distances = []
    origins = np.load(f / "base.npz")["points"][:, :667]
    valid = np.min(b.evaluate(pts), axis=0) >= 0
    require(valid.any(), "no survivors to price")
    for point in pts[valid]:
        distances.append(np.maximum(origins - point[:667], 0).sum(axis=1).tolist())
    print("full survivors", valid, "distance", np.min(distances, axis=0), flush=True)
    save(
        f / (a.name + "-start.json"), {"valid": valid.tolist(), "distances": distances}
    )
    for step in range(a.rounds):
        v = b.base + x[:667].sum()
        slack = b.rows @ x - b.rhs
        weights = np.zeros(len(b.rhs))
        weights[active] = y
        gaps = b.evaluate(pts)
        survive = gaps.min(axis=0) >= 0
        print("start", step, v, survive, time.process_time() - t, flush=True)
        rng = np.random.default_rng(a.seed + step)
        hot = ids[weights[ids] > 1e-8]
        live = ids[(weights[ids] <= 1e-8) & (slack[ids] < 0.2)]
        if survive.any():
            live = live[gaps[live][:, survive].min(axis=1) == 0]
        if len(live) > a.batch:
            live = rng.choice(live, size=a.batch, replace=False)
        cool = ids[(weights[ids] <= 1e-8) & (slack[ids] >= 0.2) & (slack[ids] < 0.96)]
        cool = rng.choice(cool, size=min(len(cool), a.cool), replace=False)
        candidates = np.r_[hot, live, cool]
        q = pack(b.rows, candidates)
        g = np.full((len(q), 61), 1000, dtype=np.int16)
        if survive.any():
            g[:, : survive.sum()] = gaps[candidates][:, survive]
        hits, stats = price(
            a.lib, raw, q, g, slack[candidates], len(candidates), True, a.cap
        )
        require(len(hits) < a.cap, "pool cap")
        print("hits", len(hits), stats.tolist(), time.process_time() - t, flush=True)
        if not len(hits):
            records.append(
                {
                    "step": step,
                    "v": float(v),
                    "stats": stats.tolist(),
                    "cpu": time.process_time() - t,
                }
            )
            continue
        left, right = candidates[hits[:, 0]], candidates[hits[:, 1]]
        bonus = hits[:, 2]
        order = np.argsort(
            slack[left] + slack[right] - bonus - 2 * hits[:, 3], kind="stable"
        )
        novel = []
        for i in order:
            l, r = sorted([int(left[i]), int(right[i])])
            if (l, r) in history:
                continue
            u = b.rows.indices[b.rows.indptr[l] : b.rows.indptr[l + 1]].tolist()
            w = b.rows.indices[b.rows.indptr[r] : b.rows.indptr[r + 1]].tolist()
            row = [l, r, int(bonus[i]), int(b.rhs[l]), int(b.rhs[r]), u, w]
            novel.append((sorted(u + w), sum(row[2:5])))
            new.append(row)
            history.add((l, r))
            if len(novel) >= a.keep:
                break
        if not novel:
            continue
        b = expand(b, novel)
        info = {
            "step": step,
            "candidates": len(candidates),
            "stats": stats.tolist(),
            "added": len(novel),
            "rows": len(b.rhs),
            "prior_lp": float(v),
            "cpu": time.process_time() - t,
            "prior": n,
            "remaining": (b.evaluate(pts).min(axis=0) >= 0).tolist(),
        }
        print(info, flush=True)
        records.append(info)
        name = f / (a.name + str(step))
        save(name.with_suffix(".info"), info)
        save(name.with_suffix(".extra"), new[seed_count:])
        if not any(info["remaining"]):
            break
    save(f / (a.name + "-log.json"), records)


if __name__ == "__main__":
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("folder", type=Path)
    p.add_argument("lib", type=Path)
    p.add_argument("name")
    p.add_argument("points", nargs="+", type=Path)
    p.add_argument("--start", default="paid7")
    p.add_argument("--seed", type=int, default=14290)
    p.add_argument("--batch", type=int, default=4300)
    p.add_argument("--cool", type=int, default=1300)
    p.add_argument("--rounds", type=int, default=10)
    p.add_argument("--cap", type=int, default=1000000)
    p.add_argument("--keep", type=int, default=1200)
    main(p.parse_args())
