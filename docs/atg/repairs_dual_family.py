"""Cross-origin transfer with a fixed grammar of edits and a compact exact margin geometry."""

import argparse
import json
import time
from pathlib import Path

import numpy as np
from active_parity_project import incidence
from alternatives_dual import save
from cursors_dual_rank import pivot
from foundry_face import digest, require
from repairs_dual_exchange import initial
from repairs_dual_history import paid_metric, rankings, snapshots, whiten
from repairs_dual_hits import points
from repairs_dual_swaps import loadkeys
from turns_branch import load
from turns_dual_survivors import menu


def margins(A, B, origins, sites):
    return B[:, None] - A @ origins.T, A[:, sites].toarray()


def geometry(d, fee):
    """Preserve the exact Gram of flattened, signed additive margins without constructing it."""
    u = d.mean(1, keepdims=True)
    v = fee.mean(1, keepdims=True)
    return np.column_stack(
        [
            np.sqrt(fee.shape[1]) * (d - u),
            np.sqrt(d.shape[1]) * (v - fee),
            np.sqrt(d.shape[1] * fee.shape[1]) * (u - v),
        ]
    )


def grid(origins, sites):
    panel = (
        origins[:, None, :] + np.eye(origins.shape[1], dtype=np.int64)[None, sites, :]
    ).reshape(-1, origins.shape[1])
    unique, idx = np.unique(panel, axis=0, return_index=True)
    return unique, idx


def score(A, B, origins, sites):
    unique, idx = grid(origins, sites)
    d, fee = margins(A, B, origins, sites)
    hits = (d[:, :, None] > fee[:, None, :]).reshape(len(B), -1)[:, idx]
    for lo in range(0, len(B), 1500):
        s = slice(lo, lo + 1500)
        require(
            np.array_equal(hits[s], A[s] @ unique.T < B[s, None]), "factor identity"
        )
    return hits, unique, d, fee


def shortlist(hits, root, n):
    # Uniformly retain at most n rows per training signature, including zero.
    packed = np.packbits(hits, axis=1)
    quotas = {}
    keep = []
    for i in np.argsort(-root, kind="stable"):
        sig = packed[i].tobytes()
        m = quotas.get(sig, 0)
        if m < n:
            keep.append(i)
            quotas[sig] = m + 1
    return np.array(sorted(keep)), len(quotas)


def swap_sample(folder):
    bank = loadkeys(folder)
    keys = list(bank)
    cols = np.load(folder / "swaps.npy", mmap_mode="r")
    sampled = np.random.default_rng(10853).choice(len(cols), 65536, replace=False)
    z = cols[sampled]
    positions = sampled[z[:, 3] > 0]
    z = cols[positions]
    selected, idx = np.unique(z[:, :3].ravel(), return_inverse=True)
    M = incidence([keys[i] for i in selected], 667)
    costs = np.array([bank[keys[i]] for i in selected], np.int64)
    i, j, k = idx.reshape(-1, 3).T
    return M[i] + M[j] + M[k], costs[i] + costs[j] + costs[k] + z[:, 3], positions


def run(a):
    t = time.process_time()
    root = a.parent / "branch"
    f = a.folder
    _, _, sites, origins = initial(a.parent)
    b, d = load(root / "pass5")
    H = paid_metric(root, b)
    hist = snapshots(root)
    del b, d
    stats = []
    for name in ["deletion", "substitution"]:
        if name == "deletion":
            A, B = menu(json.loads((f / "drop.pool").read_bytes()))
            ids = np.arange(len(B))
        else:
            A, B, ids = swap_sample(f)
        for mask in [origins[:, 155] == 3, origins[:, 155] == 2]:
            train = origins[mask]
            tag = f"{name}-{len(train)}"
            hits, unique, d, fee = score(A, B, train, sites)
            prior = B - A @ hist[0][-1]
            keep, signatures = shortlist(hits, prior, 32)
            x = hits[keep]
            orders = rankings(A[keep], B[keep], hist, x, 32, H)
            z = whiten(geometry(d[keep], fee[keep]))
            w = 0.05 + x.mean(1)
            orders["factor"] = pivot(z, w, np.arange(len(w)), 32)
            orders["factor_null"] = pivot(
                np.random.default_rng(1432).permutation(z), w, np.arange(len(w)), 32
            )
            saved = {k: ids[keep[v]].tolist() for k, v in orders.items()}
            rec = {
                "tag": tag,
                "train": np.flatnonzero(mask).tolist(),
                "signatures": signatures,
                "menu": len(B),
                "choices": len(keep),
                "orders": saved,
                "time": time.process_time() - t,
            }
            lock = f / f"family-{tag}.json"
            save(lock, rec)
            # Held and out-of-product scores are first used after nominations have been written.
            held, other, _, _ = score(A, B, origins[~mask], sites)
            known = points(root)[:, :667]
            used = set(map(tuple, unique)).union(map(tuple, other))
            outside = np.array([row for row in known if tuple(row) not in used])
            require(
                len(used) == len(unique) + len(other) == 1038 and len(outside) == 188,
                "disjoint families",
            )
            alt = A @ outside.T < B[:, None]
            report = {
                **rec,
                "digest": digest(lock),
                "orders": None,
                "sizes": [len(unique), len(other), len(outside)],
                "caps": [int(z.any(axis=0).sum()) for z in [hits, held, alt]],
                "restricted": [
                    int(z[keep].any(axis=0).sum()) for z in [hits, held, alt]
                ],
                "grade": {},
            }
            print(
                tag,
                report["menu"],
                len(keep),
                signatures,
                report["sizes"],
                report["caps"],
                report["restricted"],
                flush=True,
            )
            for rule, rank in orders.items():
                grades = []
                for k in (1, 4, 8, 16, 32):
                    chosen = keep[rank[:k]]
                    grades.append(
                        [int(z[chosen].any(axis=0).sum()) for z in [hits, held, alt]]
                    )
                report["grade"][rule] = grades
                print(rule, grades, flush=True)
            report["cpu"] = time.process_time() - t
            stats.append(report)
            save(f / "family.json", stats)


if __name__ == "__main__":
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("parent", type=Path)
    p.add_argument("folder", type=Path)
    run(p.parse_args())
