"""Generate and check shared-topology projection prices for a numerical LP cover."""

import ctypes
from pathlib import Path

import numpy as np
from construct_points_check import observations


def columns(name):
    """Return one-based informative sites and their reference-polarized tip rows."""
    obs, ref = observations(name)
    raw = np.tile(np.array(ref, dtype=np.int32), (len(obs) + 1, 1))
    for j, o in enumerate(obs):
        for k, v in o.items():
            raw[j, k - 1] = v
    counts = np.column_stack([(raw == i).sum(axis=0) for i in [1, 2, 4, 8]])
    active = np.where((counts > 1).sum(axis=1) >= 2)[0]
    seq = np.zeros((len(active), len(obs)), np.uint8)
    for k, i in enumerate(active):
        d = {raw[-1, i]: 0}
        seq[k] = [d.setdefault(x, len(d)) for x in raw[:-1, i]]
    return active + 1, seq


def ptr(x):
    return ctypes.c_void_p(x.ctypes.data)


def generator(name, library):
    """price(p) takes full site prices p[site-1] and returns {(sorted one-based site ids with duplicates): debit}."""
    active, seq = columns(name)
    data = []
    codes = []
    n = len(seq[0])
    width = (n + 63) // 64
    for i, s in enumerate(seq):
        for v in range(1, int(s.max()) + 1):
            if (s == v).sum() < 2 or (s == 0).sum() < 1:
                continue
            codes.append((i, v))
            for u in (0, v):
                data.append(
                    np.packbits(s == u, bitorder="little")
                    .tobytes()
                    .ljust(width * 8, b"\0")
                )
    bits = np.frombuffer(b"".join(data), dtype=np.uint64)
    ids = np.array([i for i, v in codes], dtype=np.int32)
    fn = ctypes.CDLL(str(Path(library).resolve())).triples
    fn.restype = None

    def price(p):
        out = np.zeros((len(ids), 5), dtype=np.int32)
        pp = np.ascontiguousarray(p[active[ids] - 1], dtype=np.float64)
        fn(len(ids), width, ptr(bits), ptr(pp), ptr(ids), ptr(out))
        offers = {}
        for i, j, k, f, _ in np.unique(out[out[:, 3] != 0], axis=0):
            keys = [int(active[ids[t]]) for t in (i, j, k)]
            if f < 0:
                keys.append(keys[-f - 1])
            key = tuple(sorted(keys))
            offers[key] = max(offers.get(key, 0), int(f) if f > 0 else 3)
        return offers

    def stars(p):
        out = np.zeros((len(ids), 11), dtype=np.int32)
        pp = np.ascontiguousarray(p[active[ids] - 1], dtype=np.float64)
        call = ctypes.CDLL(str(Path(library).resolve())).stars
        call.restype = None
        call(len(ids), width, ptr(bits), ptr(pp), ptr(ids), ptr(out))
        offers = {}
        for i, j, k, l, *ranks in np.unique(out[out[:, 4:].max(axis=1) > 0], axis=0):
            keys = tuple(sorted(int(active[ids[t]]) for t in (i, j, k, l)))
            offers[keys] = tuple(sorted(map(int, ranks)))
        return offers

    price.stars = stars
    return price
