"""Reconstruct necessary letter paths traversing forced support bridges."""

import ctypes

import numpy as np


def build(b, raw, p, caps, ids, lib):
    d = ctypes.CDLL(str(lib.resolve()))
    P, I = ctypes.c_void_p, ctypes.c_int
    f = d.bridge
    f.argtypes = [P, I, P, P, I, P, P, P, P, P]
    caps = caps.astype(np.int32)
    stats = np.zeros(4, np.int32)
    log = np.zeros((667 * 298, 4), np.int32)
    n = f(
        raw.ctypes.data,
        len(b.B),
        b.offsets.ctypes.data,
        b.sites.ctypes.data,
        len(ids),
        ids.ctypes.data,
        log.ctypes.data,
        caps.ctypes.data,
        p.ctypes.data,
        stats.ctypes.data,
    )
    if n < 0:
        raise ValueError(n, stats.tolist())
    return log[:n], stats
