"""Incrementally price the prior support cache on each new score-628 challenger."""

import argparse
import time
from pathlib import Path

import numpy as np
from active_parity_project import incidence
from alternatives_dual import save
from foundry_face import require
from stitches_branch import panel
from stitches_dual_scan import pair, records


class Bank:
    def __init__(self, source):
        d = np.load(source)
        for k in (
            "B",
            "base",
            "tree",
            "root",
            "offsets",
            "sites",
            "starts",
            "rows",
            "first",
        ):
            setattr(self, k, d[k])
        require(
            len(self.offsets) == len(self.B) + 1
            and len(self.tree) == 667
            and self.offsets[-1] == self.starts[-1],
            "cache dimensions",
        )

    def key(self, i):
        return self.sites[self.offsets[i] : self.offsets[i + 1]].tolist()

    def slacks(self, x):
        require(
            x.shape == self.tree.shape and x.min() >= 0 and x.max() <= 253, "assignment"
        )
        gap = self.base.copy()
        delta = x - self.tree
        for j in np.flatnonzero(delta):
            ids = self.rows[self.starts[j] : self.starts[j + 1]]
            gap[ids] += np.int16(delta[j])
        return gap


def priority(bank, gap, fee, quota, targets, rng, mode):
    eligible = np.flatnonzero(gap == fee)
    if len(eligible) <= quota:
        return eligible
    if mode == "uniform":
        return rng.choice(eligible, quota, replace=False)
    signed = bank.base[eligible] - fee
    if mode == "signed":
        order = np.lexsort((rng.random(len(signed)), -signed))
        mid = quota // 2
        return np.r_[
            eligible[order[:mid]],
            rng.choice(eligible[order[mid:]], quota - mid, replace=False),
        ]
    groups = [
        eligible[signed >= 2],
        eligible[signed == 1],
        eligible[(signed == 0) & (eligible < bank.first)],
        eligible[(signed == 0) & (eligible >= bank.first)],
    ]
    selected = []
    for group, frac in zip(groups, [0.30, 0.26, 0.23, 0.21], strict=True):
        if not len(group):
            continue
        n = min(len(group), max(1, int(quota * frac)))
        # Cover the improving sites before spending more queries on repeated alternatives.
        for j in targets:
            intersect = np.intersect1d(
                group,
                bank.rows[bank.starts[j] : bank.starts[j + 1]],
                assume_unique=True,
            )
            if len(intersect):
                selected.extend(
                    rng.choice(
                        intersect,
                        min(len(intersect), n // (3 * len(targets))),
                        replace=False,
                    )
                )
        m = min(len(group), n)
        selected.extend(rng.choice(group, m, replace=False))
    return np.unique(selected)


def winners(edges, labels, costs, X, live):
    if not len(edges):
        return []
    q = incidence(labels, 667) @ X.T - costs[:, None]
    # Compress exact target response classes before processing prolific endpoint pairs.
    _, idx = np.unique(q.astype(np.int16), axis=0, return_inverse=True)
    ids = idx.ravel()
    left, right, bonus = edges[:, :3].T
    token = (ids[left] * (int(ids.max()) + 1) + ids[right]) * 512 + bonus
    xx = np.unique(token, return_index=True)[1]
    remaining = live.copy()
    kept = []
    for _ in range(8):
        value = 0
        for lo in range(0, len(xx), 1500):
            ix = xx[lo : lo + 1500]
            m = q[left[ix]] + q[right[ix]] < bonus[ix, None]
            gain = np.sum(m[:, remaining], axis=1)
            at = int(np.argmax(gain))
            if gain[at] > value:
                value = gain[at]
                idx = ix[at]
                subset = m[at]
        if not value:
            break
        remaining[subset] = False
        kept.append(int(idx))
    return records(edges[kept], labels, costs)


def run(a):
    t = time.process_time()
    X = panel(a.points)[:, :667]
    raw = np.load(a.cursors / "dual/base.npz")["raw"]
    bank = Bank(a.folder / "cache.npz")
    require(np.max(X.sum(1)) == 253, "budget")
    live = np.ones(len(X), bool)
    stats = []
    cuts = []
    singles = []
    rng = np.random.default_rng(a.seed)
    order = np.arange(len(X))
    if a.reverse:
        order = order[::-1]
    for i in order:
        if not live[i]:
            continue
        if len(stats) >= a.rounds:
            break
        gap = bank.slacks(X[i])
        single = np.flatnonzero(gap < 0)
        if len(single):
            keys = [bank.key(k) for k in single]
            q = incidence(keys, 667) @ X.T - bank.B[single, None]
            while np.any(q[:, live] < 0):
                k = int(np.argmax(np.sum(q[:, live] < 0, axis=1)))
                live[q[k] < 0] = False
                singles.append([keys[k], int(bank.B[single[k]])])
        info = [0] * 4
        if live[i]:
            targets = np.flatnonzero(X[i] < bank.tree)
            groups = [
                priority(bank, gap, c, a.size, targets, rng, a.mode)
                for c in range(a.slack + 1)
            ]
            ids = np.concatenate(groups)
            labels = [bank.key(k) for k in ids]
            fees = gap[ids, None]
            cost = bank.B[ids]
            require(
                np.array_equal(incidence(labels, 667) @ X[i] - cost, fees[:, 0]),
                "sparse updates",
            )
            left = len(ids) if a.both else len(groups[0])
            edges, counts = pair(
                a.library,
                raw,
                labels,
                fees,
                left,
                1,
                len(ids) * (len(ids) - 1) // 2 + 1,
            )
            info = counts.tolist()
            new = winners(edges, labels, cost, X, live)
            for pair_keys, B, r in new:
                live &= np.sum(incidence(pair_keys, 667) @ X.T, axis=0) >= sum(B) + r
            cuts.extend(new)
        data = {
            "i": int(i),
            "distance": int(np.maximum(X[i] - bank.tree, 0).sum()),
            "single": len(single),
            "pairs": info,
            "cuts": len(cuts),
            "singles": len(singles),
            "covered": int((~live).sum()),
            "total": len(X),
            "cpu": time.process_time() - t,
        }
        stats.append(data)
        print(data, flush=True)
        save(a.folder / (a.name + ".single"), singles)
        save(a.folder / (a.name + ".json"), cuts)
        save(a.folder / (a.name + ".stats"), stats)
        save(a.folder / (a.name + ".left"), np.flatnonzero(live).tolist())


if __name__ == "__main__":
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("folder", type=Path)
    p.add_argument("cursors", type=Path)
    p.add_argument("library", type=Path)
    p.add_argument("name")
    p.add_argument("points", type=Path, nargs="+")
    p.add_argument("--size", type=int, default=300)
    p.add_argument("--rounds", type=int, default=80)
    p.add_argument("--slack", type=int, default=1)
    p.add_argument("--seed", type=int, default=5145)
    p.add_argument(
        "--mode", choices=["signed", "balanced", "uniform"], default="balanced"
    )
    p.add_argument("--reverse", action="store_true")
    p.add_argument("--both", action="store_true")
    run(p.parse_args())
