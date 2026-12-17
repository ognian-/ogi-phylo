"""Freeze equal-slot retention and distinguish generated strict hits before grading."""

import argparse
import json
import time
from pathlib import Path

import numpy as np
from active_parity_project import incidence, query
from alternatives_dual import POLICIES, SEED, SITES, data, order, save
from foundry_face import digest, require


def menu(items):
    result = {}
    for key, v in items:
        require(
            type(v) is int
            and 0 < v < 2**31
            and 2 <= len(key) <= 32
            and all(type(x) is int and 0 <= x < SITES for x in key)
            and list(key) == sorted(set(key)),
            "proposal syntax",
        )
        k = tuple(key)
        result[k] = max(result.get(k, 0), v)
    return result


def read(path):
    return menu(json.loads(path.read_text()))


def combine(menus):
    pool = {}
    for m in menus:
        for k, v in m.items():
            pool[k] = max(pool.get(k, 0), v)
    return pool


def gaps(m, pts):
    return (
        np.array(list(m.values()))[:, None]
        - incidence(list(m), SITES) @ pts[:, :SITES].T
    )


def freeze(root, folder):
    start = time.process_time()
    inputs, s = data(root, folder)
    paths = {k: folder / (k + "-offers.json") for k in POLICIES}
    own = {k: read(path) for k, path in paths.items()}
    all_rows = combine(own.values())
    g = gaps(all_rows, inputs[0])
    strict = np.flatnonzero(g.max(axis=1) > 1e-7)
    tie = np.flatnonzero(g.max(axis=1) <= 1e-7)
    choose = np.random.default_rng(SEED + 2)
    ids = np.r_[strict, choose.choice(tie, min(4096, len(tie)), replace=False)]
    choose.shuffle(ids)
    rows = list(all_rows)
    selected = {rows[i]: all_rows[rows[i]] for i in ids}
    keys = list(selected)
    picks, _gap = order(keys, np.array(list(selected.values())), inputs, 64)
    retain = {
        label: [[keys[i], selected[keys[i]]] for i in v] for label, v in picks.items()
    }
    hits = {
        rows[i]: all_rows[rows[i]] for i in np.flatnonzero(g[:, :2].max(axis=1) > 1e-7)
    }
    old = (
        read(folder / "seed-hits.json")
        if (folder / "seed-hits.json").exists()
        else {k: v for k, v in hits.items() if k in own["direct"]}
    )
    require(old and set(old.items()) <= set(hits.items()), "origin")
    save(
        folder / "seed-hits.json"
        if not (folder / "seed-hits.json").exists()
        else folder / "direct-hits.json",
        list(old.items()),
    )
    save(folder / "more-hits.json", [(k, v) for k, v in hits.items() if k not in old])
    save(folder / "union.json", list(selected.items()))
    save(folder / "orders.json", retain)
    stats = {
        "offer_count": len(rows),
        "strict": len(strict),
        "tie": len(tie),
        "slots": 64,
        "pool": len(selected),
        "seed_hits": len(hits),
        "cpu": time.process_time() - start,
    }
    stats["files"] = {
        p.name: digest(p)
        for p in [
            *paths.values(),
            folder / "union.json",
            folder / "orders.json",
            folder / "seed-hits.json",
            folder / "more-hits.json",
            folder / "seeds.json",
            folder / "design.txt",
        ]
    }
    save(folder / "freeze.json", stats)
    print(stats, flush=True)
    raw = s["raw"]
    out = query(
        root / "atg-active.yHXtlBEJ/parity/retest-follow/network",
        raw,
        list(hits),
        5_000_000,
    )
    actual = out[:, 2] - incidence(list(hits), SITES) @ raw.max(axis=1)
    require(np.all(actual >= np.array(list(hits.values()))), "pricing discrepancy")
    save(
        folder / "probe.json",
        {
            "result": out.tolist(),
            "debits": actual.tolist(),
            "cost": time.process_time() - start,
        },
    )


if __name__ == "__main__":
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("folder", type=Path)
    p.add_argument("--root", type=Path, default=Path("../ogi-phylo-results"))
    a = p.parse_args()
    freeze(a.root, a.folder)
