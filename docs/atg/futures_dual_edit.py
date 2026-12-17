"""Generate signed completions and cross newly priced operands with the current bank."""

import argparse
import itertools
import time
from pathlib import Path

import numpy as np
from active_parity_project import incidence
from alternatives_dual import save
from cursors_growth_pairs import prices
from foundry_face import require
from futures_dual_prices import Bank, priority, winners
from stitches_branch import panel
from stitches_dual_scan import pair


def completions(k, up, down, rng):
    original = set(k)
    cost = sorted(original & up)
    supply = sorted(down - original)
    for count in range(min(len(cost), 2) + 1):
        for delete in itertools.combinations(cost, count):
            base = original - set(delete)
            if delete:
                yield tuple(sorted(base))
            if len(base) == 32:
                mutable = sorted(base - down)
                if not mutable:
                    continue
                base = base - {int(rng.choice(mutable))}
            for size in range(1, min(2, 32 - len(base)) + 1):
                for added in itertools.combinations(supply, size):
                    yield tuple(sorted(base | set(added)))


def cohort(bank, x, rng, batch):
    gap = bank.slacks(x)
    up = set(map(int, np.flatnonzero(x > bank.tree)))
    down = set(map(int, np.flatnonzero(x < bank.tree)))
    groups = []
    for i in [0, 1]:
        candidates = np.flatnonzero(gap == i)
        positives = np.flatnonzero((gap == i) & (bank.base > i))
        groups.extend(
            rng.choice(candidates, min(len(candidates), batch // 3), replace=False)
        )
        groups.extend(
            rng.choice(positives, min(len(positives), batch // 3), replace=False)
        )
        for site in up:
            local = bank.rows[bank.starts[site] : bank.starts[site + 1]]
            local = local[gap[local] == i]
            groups.extend(
                rng.choice(
                    local, min(len(local), batch // (3 * len(up))), replace=False
                )
            )
    pool = set()
    for j in np.unique(groups):
        pool.update(completions(bank.key(j), up, down, rng))
    return {k for k in pool if 2 <= len(k) <= 32}


def run(a):
    t = time.process_time()
    f = a.folder
    bank = Bank(f / "cache.npz")
    raw = np.load(a.cursors / "dual/base.npz")["raw"]
    X = panel(a.points)[:, :667]
    rng = np.random.default_rng(a.seed)
    prim = {}
    stats = np.zeros(5, np.int64)
    query = set()
    for i, x in enumerate(X):
        subset = sorted(cohort(bank, x, rng, a.batch))
        if len(subset) > a.limit:
            subset = [
                subset[j] for j in rng.choice(len(subset), a.limit, replace=False)
            ]
        query.update(subset)
    print("proposed", len(query), time.process_time() - t, flush=True)
    total = sorted(query)
    for j in range(0, len(total), 4000):
        group = total[j : j + 4000]
        M, _, _, charge, counts = prices(
            a.cursors / "growth", raw, group, raw.max(1).astype(int)
        )
        stats += counts
        require(np.min(M @ bank.tree - charge) >= 0, "tree consistency")
        q = M @ X.T - charge[:, None]
        for k in np.flatnonzero((charge > 0) & (q.min(1) <= 1)):
            prim[group[k]] = int(charge[k])
        if j % 20000 == 0:
            print(
                "done",
                j,
                len(prim),
                int(np.min(q)),
                time.process_time() - t,
                flush=True,
            )
    save(f / (a.name + ".prices"), list(prim.items()))
    keys = list(prim)
    B = np.array(list(prim.values()), np.int64)
    M = incidence(keys, 667)
    q = M @ X.T - B[:, None]
    roots = M @ bank.tree - B
    live = np.ones(len(X), bool)
    singles = []
    hit = q < 0
    while hit[:, live].any():
        k = int(np.argmax(hit[:, live].sum(1)))
        singles.append([keys[k], int(B[k])])
        live[hit[k]] = False
    save(f / (a.name + ".single"), singles)
    print(
        "single",
        len(singles),
        "remaining",
        np.flatnonzero(live).tolist(),
        time.process_time() - t,
        flush=True,
    )
    allhits = []
    log = []
    for i, x in enumerate(X):
        if not live[i]:
            continue
        gap = bank.slacks(x)
        target = np.flatnonzero(x < bank.tree)
        associated = {}
        for fee in (0, 1):
            selected = np.flatnonzero(q[:, i] == fee)
            count = min(a.size, len(selected))
            signed = selected[np.lexsort((rng.random(len(selected)), -roots[selected]))]
            keep = np.r_[
                signed[: count // 2],
                rng.choice(signed[count // 2 :], count - count // 2, replace=False),
            ]
            for k in keep:
                associated[keys[k]] = int(B[k])
            indices = priority(bank, gap, fee, a.size // 2, target, rng, "balanced")
            for k in indices:
                u = tuple(bank.key(k))
                associated[u] = max(int(bank.B[k]), associated.get(u, 0))
        labels = list(associated)
        prices0 = np.array(list(associated.values()), np.int64)
        price = incidence(labels, 667) @ x - prices0
        order = np.argsort(price, kind="stable")
        labels = [labels[k] for k in order]
        left = len(labels) if a.both else int(sum(price == 0))
        prices0 = prices0[order]
        edges, measures = pair(
            a.library,
            raw,
            labels,
            price[order, None],
            left,
            1,
            len(labels) * (len(labels) - 1) // 2 + 1,
        )
        new = winners(edges, labels, prices0, X, live)
        for group, cost, rank in new:
            live &= np.sum(incidence(group, 667) @ X.T, axis=0) >= sum(cost) + rank
        allhits.extend(new)
        data = {
            "i": i,
            "n": len(labels),
            "stats": measures.tolist(),
            "cuts": len(allhits),
            "remaining": np.flatnonzero(live).tolist(),
            "cpu": time.process_time() - t,
        }
        log.append(data)
        print(data, flush=True)
        save(f / (a.name + ".json"), allhits)
        save(
            f / (a.name + ".info"),
            {"work": stats.tolist(), "n": len(prim), "search": log},
        )
    save(f / (a.name + ".json"), allhits)


if __name__ == "__main__":
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("folder", type=Path)
    p.add_argument("cursors", type=Path)
    p.add_argument("library", type=Path)
    p.add_argument("name")
    p.add_argument("points", nargs="+", type=Path)
    p.add_argument("--size", type=int, default=600)
    p.add_argument("--batch", type=int, default=4000)
    p.add_argument("--limit", type=int, default=13000)
    p.add_argument("--seed", type=int, default=593)
    p.add_argument("--both", action="store_true")
    run(p.parse_args())
