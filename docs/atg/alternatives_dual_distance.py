"""Sandwich the minimum number of moved site units when occurrences may also change."""

import argparse
import json
import time
from pathlib import Path

import numpy as np
from alternatives_dual import save
from alternatives_dual_data import load
from alternatives_dual_grade import freeze
from alternatives_dual_menu import gaps, menu, read
from construct_records_bank import wire
from foundry_face import require


def relaxation(b, seed):
    """Only keep rows monotone nonincreasing in every occurrence. Drop their occurrence load."""
    mask = (b.rows[:, b.sites :] > 0).getnnz(axis=1) == 0
    a = b.rows[mask, : b.sites].tocsr()
    rhs = b.rhs[mask]
    require(np.all(a.data >= 0), "site sign")
    p = seed[: b.sites]
    slack = a @ p - rhs
    require(min(slack) >= 0, "invalid seed")
    cols = a.tocsc()
    out = []
    for i in np.flatnonzero(p):
        z, w = cols.indptr[i : i + 2]
        js = cols.indices[z:w]
        debit = cols.data[z:w] - slack[js]
        ok = np.ones(b.sites, bool)
        ok[i] = False
        # A destination must cover the loss in every threatened row.
        for k in np.flatnonzero(debit > 0):
            j = js[k]
            left, right = a.indptr[j : j + 2]
            key = a.indices[left:right]
            can = key[a.data[left:right] >= debit[k]]
            keep = ok[can]
            ok[:] = False
            ok[can] = keep
            if not np.any(ok):
                break
        for j in np.flatnonzero(ok):
            x = p.copy()
            x[i] -= 1
            x[j] += 1
            require(min(a @ x - rhs) >= 0, "incorrect relaxation")
            out.append(x)
    return np.array(out).reshape(-1, b.sites), len(rhs)


def run(folder):
    t = time.process_time()
    b = load(folder)
    pin = freeze(folder)
    pts = np.load(folder / "checked.npy")[:129]
    for i in range(0, len(pts), 32):
        require(np.all(b.verify(pts[i : i + 32]) == 625), "failed full point")
    offers = read(folder / "union.json")
    stats = json.loads((folder / "grade.json").read_text())
    require(stats["pin"] == pin, "grade identity")
    live = np.array(stats["comparisons"]["union"]["miss"][:129]) == 0
    require(np.array_equal(live, (gaps(offers, pts) <= 0).all(axis=0)), "expanded pool")
    (folder / "live.points").write_bytes(wire(pts[live]))
    menus = {"face": read(folder / "face.json"), "nominees": offers}
    for key, rows in json.loads((folder / "orders.json").read_text()).items():
        for k in range(1, 9):
            menus[f"{key}-{k}"] = menu(rows[:k])
    out = []
    for j, p in enumerate(pts[:2]):
        near, retained = relaxation(b, p)
        np.save(folder / f"relax-{j}.npy", near)
        generation = {
            "seed": j,
            "feasible_relaxed": len(near),
            "retained": retained,
            "scores": {},
        }
        distance = np.abs(pts[:, : b.sites] - p[: b.sites]).sum(axis=1) // 2
        for k, m in menus.items():
            strict = (gaps(m, pts) <= 0).all(axis=0)
            upper = int(np.min(distance[strict], initial=1000))
            count = int(np.sum((gaps(m, near) <= 0).all(axis=0)))
            lower = 0 if strict[j] else (1 if count else 2)
            require(lower <= upper, "invalid interval")
            generation["scores"][k] = {
                "lower": lower,
                "upper": upper,
                "residual": count,
            }
        print(
            j,
            len(near),
            retained,
            generation["scores"]["nominees"],
            generation["scores"]["face"],
            flush=True,
        )
        out.append(generation)
    save(folder / "distance.json", {"cpu": time.process_time() - t, "metrics": out})


if __name__ == "__main__":
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("folder", type=Path)
    a = p.parse_args()
    run(a.folder)
