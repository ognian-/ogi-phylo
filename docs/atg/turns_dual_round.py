"""Generate integral parity cuts on unrounded d10 primitives including cycle and triple rows."""

import argparse
import json
import time
from pathlib import Path

import numpy as np
from active_parity import restore
from alternatives_dual import save
from construct_records_bank import Bank
from foundry_face import digest, require
from scipy import sparse
from turns_branch import load
from turns_dual_data import numeric


def candidates(A, B, x, ids):
    """Bit signatures on currently positive columns. Full costs and all columns remain in replay."""
    positive = np.flatnonzero(x > 1e-8)
    require(np.max(np.abs(A.data)) < 128, "coefficient range")
    result = []
    for i in range(0, len(ids), 30000):
        cut = ids[i : i + 30000]
        # Include the parity of the RHS as the lowest bit.
        bits = (A[cut][:, positive].astype(np.int8).toarray() & 1).astype(
            np.uint8, copy=False
        )
        bits = np.column_stack(((B[cut] & 1).astype(np.uint8), bits))
        encoded = np.packbits(bits, axis=1, bitorder="little")
        result.extend(int.from_bytes(row.tobytes(), "little") for row in encoded)
    return result


def dependencies(keys, order, slack, limit):
    basis = {}
    hits = []
    origins = []
    for i in order:
        index = int(i)
        v = keys[index]
        mix = 0
        while v > 1:
            bit = v.bit_length()
            if bit not in basis:
                basis[bit] = v, mix | (1 << len(origins))
                origins.append(index)
                break
            w, r = basis[bit]
            v ^= w
            mix ^= r
        if v == 1:
            entries = [index]
            while mix:
                b = mix & -mix
                entries.append(origins[b.bit_length() - 1])
                mix -= b
            loss = sum(slack[j] for j in entries)
            if loss < 1 - 1e-6 and len(entries) <= 128:
                hits.append((1 - loss, tuple(sorted(entries))))
                if len(hits) >= limit:
                    break
    return hits


def rounded(A, B, recipes):
    require(
        all(t == sorted(set(t)) and 0 <= min(t) <= max(t) < len(B) for t in recipes),
        "terms",
    )
    cols = np.array([i for k in recipes for i in k], np.int32)
    ptr = np.cumsum([0] + [len(k) for k in recipes])
    E = sparse.csr_matrix(
        (np.ones(len(cols), np.int64), cols, ptr), shape=(len(recipes), len(B))
    )
    terms = (E @ A).tocsr()
    terms.data = -((-terms.data) // 2)
    terms.eliminate_zeros()
    terms.sort_indices()
    return terms, -((-(E @ B)) // 2)


def price(b, n0, x, mass, rng, limit, passes, include_derived):
    t = time.process_time()
    slack = b.rows[:n0] @ x - b.rhs[:n0]
    usable = slack < 0.44
    # Original and subsequent g rows cannot participate in another g cut.
    usable[114195:117560] = False
    usable[876707:885591] = False
    if not include_derived:
        usable[885591:] = False
    ids = np.flatnonzero(usable)
    keys = candidates(b.rows[:n0], b.rhs[:n0], x, ids)
    local = slack[ids]
    order = np.lexsort((-mass[ids], np.round(local, 8)))
    retained = {}
    for i in order:
        retained.setdefault(keys[i], i)
    reps = np.array(list(retained.values()), np.int64)
    recipes = {}
    for k in range(passes):
        penalty = np.maximum(local[reps], 0)
        if k == 0:
            value = penalty - mass[ids[reps]]
        else:
            value = penalty + 0.15 * rng.random(len(reps)) ** 3
        order = reps[np.argsort(value, kind="stable")]
        cuts = dependencies(keys, order, local, max(32, limit // passes))
        for margin, terms in cuts:
            r = tuple(sorted(int(ids[j]) for j in terms))
            recipes[r] = margin
    pool = [
        list(k)
        for k, v in sorted(recipes.items(), key=lambda z: (-z[1], len(z[0]), z[0]))[
            :limit
        ]
    ]
    print(
        "eligible",
        len(ids),
        "distinct",
        len(reps),
        "cuts",
        len(pool),
        "seconds",
        round(time.process_time() - t, 3),
        flush=True,
    )
    return pool


def run(a):
    t = time.process_time()
    folder = a.folder
    b, d = load(a.prefix)
    n = len(b.rhs)
    prior = json.loads(a.prefix.with_suffix(".info").read_text())["prior"]
    require(prior == 885591 and n > prior, "deeper premises")
    x, y, active = d["x"], d["y"], d["active"]
    rng = np.random.default_rng(8149)
    records = []
    menus = []
    for i in range(a.rounds):
        v = b.base + x[: b.sites].sum()
        print("start", i, v, time.process_time() - t, flush=True)
        mass = np.zeros(len(b.rhs))
        mass[active] = y
        fresh = price(b, n, x, mass, rng, a.limit, a.passes, not a.ordinary)
        if not fresh:
            break
        first = len(b.rhs)
        M, rhs = rounded(b.rows[:n], b.rhs[:n], fresh)
        gap = rhs - M @ x
        require(np.min(gap) > 1e-7, "non-violated row")
        menus.extend(fresh)
        b = Bank(
            667, 375, sparse.vstack((b.rows, M), format="csr"), np.r_[b.rhs, rhs], {}
        )
        old = active[y > 1e-9]
        v, x, y, active = restore(
            b, b.rows, b.rhs, np.r_[old, np.arange(first, len(b.rhs))]
        )
        exact = numeric(b, v, x, y, active)
        prices = active[y > 1e-9]
        paid = prices[prices >= n] - n
        record = {
            "round": i,
            "added": len(fresh),
            "paid": len(paid),
            "paid_new": int(sum(prices >= first)),
            "rows": len(b.rhs),
            "score": float(v),
            "exact": exact,
            "pairs": sum(max(menus[j]) >= 885591 for j in paid),
            "cpu": time.process_time() - t,
        }
        print(record, flush=True)
        records.append(record)
        save(
            folder / (a.name + ".json"),
            {
                "seed": digest(a.prefix.with_suffix(".npz")),
                "rows": n,
                "origin": str(a.prefix),
                "log": records,
                "recipes": menus,
            },
        )
        np.savez(folder / (a.name + ".npz"), x=x, y=y, active=active, B=b.rhs)


if __name__ == "__main__":
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("folder", type=Path)
    p.add_argument("prefix", type=Path)
    p.add_argument("name")
    p.add_argument("--rounds", type=int, default=5)
    p.add_argument("--limit", type=int, default=500)
    p.add_argument("--passes", type=int, default=15)
    p.add_argument("--ordinary", action="store_true")
    run(p.parse_args())
