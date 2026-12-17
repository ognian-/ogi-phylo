"""Exploit overlap of tight projection labels by collecting all equal-path implications."""

import ctypes

import numpy as np


def paths(raw, b, q, lib):
    raw = np.ascontiguousarray(raw, dtype=np.uint8)
    q = np.ascontiguousarray(q, dtype=np.int16)
    n, m = raw.shape
    assert (
        (n, m) == (667, 298)
        and b.offsets.dtype == np.int32
        and b.sites.dtype == np.uint16
    )
    p = np.zeros((n, m), np.int32)
    log = np.zeros((n * m, 4), np.int32)
    d = ctypes.CDLL(str(lib.resolve()))
    d.paths.argtypes = [ctypes.c_void_p, ctypes.c_int] + [ctypes.c_void_p] * 5
    k = d.paths(
        raw.ctypes.data,
        len(b.B),
        q.ctypes.data,
        b.offsets.ctypes.data,
        b.sites.ctypes.data,
        p.ctypes.data,
        log.ctypes.data,
    )
    if k < 0:
        raise ValueError(k)
    return p, log[:k]
