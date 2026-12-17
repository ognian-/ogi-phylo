"""Enumerate viable completions of site partitions and propagate agreement."""

import ctypes

import numpy as np


def propagate(b, raw, p, caps, ids, lib, budget=15000):
    sizes = np.array([len(np.unique(v)) for v in p])
    query = np.flatnonzero((sizes > caps) & (sizes <= 32) & (caps > 1)).astype(np.int32)
    assert p.dtype == np.int32 and p.flags.c_contiguous and raw.dtype == np.uint8
    caps = caps.astype(np.int32)
    d = ctypes.CDLL(str(lib.resolve()))
    P, I = ctypes.c_void_p, ctypes.c_int
    f = d.merge
    f.argtypes = [P, I, P, P, I, P, P, I, P, P, P, I, P]
    stats = np.zeros((len(query), 8), np.int32)
    merges = np.zeros((len(query) * 32, 3), np.int32)
    n = f(
        raw.ctypes.data,
        len(b.B),
        b.offsets.ctypes.data,
        b.sites.ctypes.data,
        len(query),
        p.ctypes.data,
        query.ctypes.data,
        len(ids),
        ids.ctypes.data,
        stats.ctypes.data,
        caps.ctypes.data,
        budget,
        merges.ctypes.data,
    )
    if n < 0:
        raise ValueError(n)
    return stats, merges[:n]
