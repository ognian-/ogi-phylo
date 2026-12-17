"""Counterexample-directed projection substitutions. Every retained proposal is advisory until replay."""

import argparse
import ctypes
import json
import time
from pathlib import Path

import numpy as np
from active_parity_project import incidence
from alternatives_dual import save
from construct_records_bank import decode
from cursors_growth_pairs import prices
from foundry_face import require


def labels(raw, keys):
    out = np.empty((len(keys), raw.shape[1]), np.uint16)
    for i, k in enumerate(keys):
        require(0 < len(k) <= 32 and tuple(sorted(set(k))) == k, "operand sites")
        packed = (
            raw[list(k)].astype(np.uint64)
            << (np.arange(len(k), dtype=np.uint64) * 2)[:, None]
        ).sum(0)
        out[i] = np.unique(packed, return_inverse=True)[1].ravel()
    return out


def rank(library, words, pool):
    fn = ctypes.CDLL(str(library.resolve())).batch
    P, U = ctypes.c_void_p, ctypes.c_uint
    fn.argtypes = [P, U, P, U, P]
    fn.restype = ctypes.c_int
    ids = np.ascontiguousarray(pool, dtype=np.uint32)
    result = np.zeros(len(ids), np.uint16)
    require(
        ids.shape == (len(result), 3)
        and words.dtype == np.uint16
        and words.flags.c_contiguous
        and words.shape[1] == 298
        and len(ids) > 0
        and ids.max() < len(words),
        "price dimensions",
    )
    require(
        fn(words.ctypes.data, len(words), ids.ctypes.data, len(ids), result.ctypes.data)
        == 0
        and result.max() < 298,
        "rank",
    )
    return result.astype(np.int64)


def initial(parent):
    d = parent / "branch"
    rows = json.loads((d / "charged.json").read_text())
    known = {}
    for operands, ds, r in rows:
        for cs, v in zip(operands, ds, strict=True):
            require(known.setdefault(tuple(cs), int(v)) == v, "known debit")
    terms = [tuple(tuple(row) for row in ops) for ops, *_ in rows]
    sites = json.loads((d / "family.json").read_text())["sites_zero_based"]
    origins = decode((d / "final.points").read_bytes(), b"POINTS2")[:, :667]
    require(len(known) == 299 and len(sites) == 45 and len(terms) == 884, "origin")
    return known, terms, sites, origins


def appraise(raw, known, terms, origins, sites, parent):
    keys = list(known)
    id = {k: j for j, k in enumerate(keys)}
    ids = np.array([[id[c] for c in term] for term in terms], dtype=int)
    words = labels(raw, keys)
    premiums = rank(parent / "triples/rank.so", words, ids)
    charges = np.array(list(known.values()))
    debits = charges[ids].sum(axis=1) + premiums
    M = incidence(keys, 667)
    A = M[ids[:, 0]] + M[ids[:, 1]] + M[ids[:, 2]]
    gap = debits[:, None] - A @ origins.T
    fee = A[:, sites].toarray()
    positive = gap.max(axis=1) > fee.min(axis=1)
    candidates = np.flatnonzero(positive & (premiums > 0))
    counts = np.zeros(len(sites), int)
    for i in candidates:
        counts += fee[i] < gap[i].max()
    print(
        "ranks",
        np.bincount(premiums).tolist(),
        "max deficits",
        np.unique(gap.max(axis=1), return_counts=True),
        "positive",
        len(candidates),
        "hit sites",
        dict(zip(sites, counts.tolist())),
        "variants",
        len(terms),
        flush=True,
    )
    pack = lambda i: [terms[i], charges[ids[i]].tolist(), int(premiums[i])]
    allrows = [pack(i) for i in np.flatnonzero(premiums > 0)]
    hits = [pack(i) for i in candidates]
    return hits, allrows


def run(a):
    t = time.process_time()
    keys, terms, sites, origins = initial(a.parent)
    raw = np.load(a.previous / "dual/base.npz")["raw"]
    generated = {}
    for term in terms:
        for site in sites:
            item = tuple(tuple(j for j in c if j != site) for c in term)
            if item != term:
                generated[item] = None
    missing = sorted({c for group in generated for c in group} - set(keys))
    _mat, _, _, cost, stats = prices(
        a.previous / "growth", raw, missing, raw.max(1).astype(int)
    )
    print("prices", len(missing), stats, "CPU", time.process_time() - t, flush=True)
    keys.update(zip(missing, map(int, cost), strict=True))
    save(a.folder / "drop.prices", list(keys.items()))
    winners, pool = appraise(raw, keys, list(generated), origins, sites, a.parent)
    save(a.folder / "drop.json", winners)
    save(a.folder / "drop.pool", pool)
    print("complete", len(winners), len(pool), time.process_time() - t, flush=True)


def cli():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("parent", type=Path)
    p.add_argument("previous", type=Path)
    p.add_argument("folder", type=Path)
    return p


if __name__ == "__main__":
    run(cli().parse_args())
