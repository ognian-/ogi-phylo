"""Reprice the pooled historical suggestions using the connector helper on new survivors."""

import argparse
import time
from pathlib import Path

import numpy as np
from active_parity_project import query
from alternatives_dual import POLICIES, price, save
from alternatives_dual_data import HERE
from alternatives_dual_menu import combine, read
from construct_records_bank import decode
from foundry_face import require


def live(root, folder):
    a = root / HERE
    seed = decode((folder / "live.points").read_bytes(), b"POINTS2")
    q = decode((a / "branch/signal.point").read_bytes(), b"POINTS2")
    x = np.load(a / "growth/wide-round.npz")["x"]
    return np.vstack([seed, q]), x


def run(root, folder):
    t = time.process_time()
    pts, x = live(root, folder)
    s = np.load(folder / "state.npz")
    helper = root / "atg-active.yHXtlBEJ/parity/retest-follow/network"
    pool = combine(read(folder / (name + "-offers.json")) for name in POLICIES)
    keys = list(pool)
    debit, flag, a, base = price(folder, s, keys)
    rhs = np.array(list(pool.values()))
    require(np.all(debit <= rhs), "conflicting metrics")
    gap = rhs[:, None] - a @ pts[:, :667].T
    lp = rhs - a @ x[:667]
    raw = s["raw"]
    use = np.flatnonzero((gap.max(axis=1) >= 0) & (rhs == debit))
    ids = sorted(
        use, key=lambda j: (-flag[j], -int((gap[j] == 0).sum()), -float(lp[j]), j)
    )
    print(
        "eligible", len(ids), int(flag[use].sum()), time.process_time() - t, flush=True
    )
    output = {}
    trace = []
    for i in range(0, min(len(ids), 8000), 500):
        select = ids[i : i + 500]
        offers = [keys[j] for j in select]
        actual = query(helper, raw, offers, 6_000_000)
        gain = actual[:, 2] - base[select] - rhs[select]
        for j, u in zip(select, gain, strict=True):
            if u > 0:
                output[keys[j]] = int(u + rhs[j])
        summary = {
            "gain": len(output),
            "probes": i + len(select),
            "native": int(actual[:, 3].sum()),
            "time": time.process_time() - t,
        }
        print(summary, flush=True)
        save(folder / "network-offers.json", list(output.items()))
        trace.append(summary)
        save(folder / "network-stats.json", trace)


if __name__ == "__main__":
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("folder", type=Path)
    p.add_argument("--root", type=Path, default=Path("../ogi-phylo-results"))
    a = p.parse_args()
    run(a.root, a.folder)
