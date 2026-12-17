"""Reconstruct pair histories with future projection pairs withheld from the base LP."""

import argparse
import hashlib
import json
import time
from pathlib import Path

import numpy as np
from active_parity import restore
from alternatives_dual import save
from bundles_integer import assess
from construct_records_bank import Bank
from foundry_face import digest, require
from preserve_branch import pay
from turns_branch import load


def group(support, nfold):
    key = np.array(sorted(set(support)), dtype="<u2").tobytes()
    return int.from_bytes(hashlib.sha256(key).digest()[:4], "little") % nfold


def assign(records, nfold):
    out = []
    for operands in records:
        values = {group(k, nfold) for k in operands}
        out.append(next(iter(values)) if len(values) == 1 else -1)
    return np.array(out, dtype=np.int32)


def restricted(b, n):
    return Bank(b.sites, b.base, b.rows[:n], b.rhs[:n], {})


def numeric(b, v, x, y, act):
    require(
        len(act) == len(set(act)) and y.min() > -1e-6 and x.min() > -1e-6, "LP support"
    )
    require(
        np.max(b.rhs - b.rows @ x) < 1e-6 and abs(v - b.base - b.rhs[act] @ y) < 1e-5,
        "LP fit",
    )
    prices = (np.arange(b.columns) < b.sites).astype(float)
    require(np.max(b.rows[act].T @ y - prices) < 1e-6, "LP load")
    return assess(b, int(v - 1e-5), pay(act, y))[0]


def prepare(parent, folder, tag, nfold):
    start = time.process_time()
    root = parent / "growth"
    predecessor = {"deeper": "search", "search": "current"}[tag]
    path = root / (tag + ".extra")
    prior = json.loads((root / (tag + ".info")).read_text())["prior"]
    previous = json.loads((root / (predecessor + ".extra")).read_bytes())
    allpairs = json.loads(path.read_bytes())
    require(allpairs[: len(previous)] == previous, "non-nested archive")
    fresh = allpairs[len(previous) :]
    n = prior + len(previous)
    folds = assign([r[-2:] for r in fresh], nfold)
    del allpairs
    del previous
    del fresh
    b, _ = load(root / tag)
    base = restricted(b, n)
    require(len(folds) == len(b.rhs) - n, "new pair count")
    old = np.load(root / (predecessor + ".npz"))
    oldn = json.loads((root / (predecessor + ".info")).read_text())["prior"]
    initial = np.load(root / (tag + "base-round.npz"))
    require(np.array_equal(initial["B"], b.rhs[:prior]), "premise archive")
    historic = old["active"][old["y"] > 1e-9]
    paid = np.r_[
        initial["active"][initial["y"] > 1e-9],
        historic[historic >= oldn] - oldn + prior,
    ]
    v, x, y, active = restore(base, base.rows, base.rhs, paid)
    exact = numeric(base, v, x, y, active)
    offers = b.rows[n:]
    gap = b.rhs[n:] - offers @ x
    require(gap.shape == folds.shape, "price shape")
    groups = [int(sum((gap > 1e-6) & (folds == i))) for i in range(nfold)]
    info = {
        "source": str(path),
        "sha": digest(path),
        "previous": predecessor,
        "n": n,
        "prior": prior,
        "v": float(v),
        "exact": exact,
        "offers": len(gap),
        "live": int(sum(gap > 1e-6)),
        "kept": groups,
        "cpu": time.process_time() - start,
    }
    print(info, flush=True)
    save(folder / (tag + "-base.json"), info)
    np.savez(
        folder / (tag + "-base.npz"),
        n=n,
        prior=prior,
        active=active,
        x=x,
        y=y,
        gap=gap,
        folds=folds,
        nfold=nfold,
    )


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("parent", type=Path)
    cli.add_argument("folder", type=Path)
    cli.add_argument("--folds", type=int, default=3)
    a = cli.parse_args()
    a.folder.mkdir(exist_ok=True, parents=True)
    for tag in ("search", "deeper"):
        prepare(a.parent, a.folder, tag, a.folds)
