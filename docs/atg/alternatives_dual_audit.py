"""Recompute the four-row selection and its short-distance witnesses from archived inputs."""

import argparse
import itertools
import json
from pathlib import Path

import numpy as np
from active_parity_project import incidence, query
from alternatives_dual import POLICIES, data, order, save
from alternatives_dual_data import load
from alternatives_dual_distance import relaxation
from alternatives_dual_grade import freeze
from alternatives_dual_menu import combine, gaps, menu, read
from construct_records_bank import decode
from foundry_face import digest, require


def verify(root, folder):
    pin = freeze(folder)
    inputs, s = data(root, folder)
    pre = read(folder / "union.json")
    keys = list(pre)
    picks, _ = order(keys, np.array(list(pre.values())), inputs, 64)
    orders = json.loads((folder / "orders.json").read_text())
    for k in POLICIES:
        expected = [(keys[i], pre[keys[i]]) for i in picks[k]]
        require(list(menu(orders[k]).items()) == expected, "ranking")
    rows = menu(orders["direct"][:4])
    save(folder / "selected.json", list(rows.items()))
    if (folder / "direct4-offers.json").exists():
        require(read(folder / "direct4-offers.json") == rows, "native selection")
    for k in ("minimax", "spectral"):
        require(menu(orders[k][:4]) == rows, "top four")
    a = query(
        root / "atg-active.yHXtlBEJ/parity/retest-follow/network",
        s["raw"],
        list(rows),
        5_000_000,
    )
    actual = a[:, 2] - incidence(list(rows), 667) @ s["raw"].max(axis=1)
    require(np.all(actual >= np.array(list(rows.values()))), "probe")
    b = load(folder)
    pts = np.load(folder / "checked.npy")
    for i in range(0, len(pts), 32):
        require(np.all(b.verify(pts[i : i + 32]) == 625), "unverified assignment")
    miss = gaps(rows, pts) > 0
    survivors = np.flatnonzero(~miss.any(axis=0))
    require(
        np.array_equal(
            pts[survivors], decode((folder / "live.points").read_bytes(), b"POINTS2")
        ),
        "new survival",
    )
    union = combine(read(folder / (k + "-offers.json")) for k in POLICIES)
    all_rows = list(union.items())
    best = 0
    hit = np.zeros(len(pts), bool)
    for i in range(0, len(union), 1024):
        matrix = gaps(dict(all_rows[i : i + 1024]), pts) > 0
        best = max(best, int(matrix.sum(axis=1).max()))
        hit |= matrix.any(axis=0)
    require(np.array_equal(hit, miss.any(axis=0)) and best < hit.sum(), "nonminimal")
    pair = menu([orders["direct"][i] for i in [0, 3]])
    require(np.array_equal(hit, (gaps(pair, pts) > 0).any(axis=0)), "pair coverage")
    save(folder / "selected2.json", list(pair.items()))
    if (folder / "direct2-offers.json").exists():
        require(read(folder / "direct2-offers.json") == pair, "pair replay")
    for seed in pts[:2]:
        candidates, _ = relaxation(b, seed)
        require(
            (gaps(pair, candidates) > 0).any(axis=0).all(), "available one-unit repair"
        )
        require(
            min(abs(pts[survivors, :667] - seed[:667]).sum(axis=1)) == 4, "distance"
        )
    cover = []
    for n in range(1, 5):
        for chosen in itertools.combinations(range(4), n):
            if np.array_equal(miss[list(chosen)].any(axis=0), miss.any(axis=0)):
                cover.append(chosen)
    result = {
        "frozen": pin,
        "best_individual": best,
        "pair_profiles": int(hit.sum()),
        "survivors": survivors.tolist(),
        "probes": a.tolist(),
        "excludes": miss.sum(axis=1).tolist(),
        "equivalent": cover,
        "signature": digest(folder / "selected.json"),
    }
    save(folder / "audit.json", result)
    print(result, flush=True)


if __name__ == "__main__":
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("folder", type=Path)
    p.add_argument("--root", type=Path, default=Path("../ogi-phylo-results"))
    a = p.parse_args()
    verify(a.root, a.folder)
