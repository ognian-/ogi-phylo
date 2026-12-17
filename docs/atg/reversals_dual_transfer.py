"""Preserve equality evidence across cohorts and combine prior 543 paths."""

import ctypes
import json
import os
import time
from pathlib import Path

import numpy as np
from active_parity_project import incidence
from futures_branch_roster import decode
from reversals_dual_verify import HERE, columns, data, extract, require


def run_cpp(raw, keys, x, pairs, lib):
    m = incidence(list(keys), 667)
    cols = np.ascontiguousarray(m.indices, dtype=np.uint16)
    ind = np.ascontiguousarray(m.indptr, dtype=np.int32)
    active = np.ascontiguousarray(
        (m @ x.T) == np.asarray(list(keys.values()))[:, None], dtype=np.uint8
    )
    pairs = np.ascontiguousarray(pairs, dtype=np.int32)
    require(
        raw.flags.c_contiguous
        and raw.shape == (667, 298)
        and raw.max() < 4
        and raw.dtype == np.uint8,
        "source",
    )
    require(
        pairs.shape == (len(pairs), 2)
        and pairs.min() >= 0
        and pairs.max() < 298
        and np.all(raw[542, pairs[:, 0]] != raw[542, pairs[:, 1]]),
        "paths",
    )
    require(
        cols.max() < 667 and x.shape == (len(x), 667) and x.min() >= 0, "candidate bank"
    )
    cap = np.ascontiguousarray(x[:, 542] + raw[542].max(), dtype=np.int32)
    graph = np.zeros((len(x), len(pairs)), np.uint64)
    hits = np.zeros(len(x), np.int32)
    answer = np.zeros_like(graph, dtype=np.int32)
    f = ctypes.CDLL(str(lib.resolve())).transfer
    P, I = ctypes.c_void_p, ctypes.c_int
    f.argtypes = [P, I, P, P, I, P, I, P, P, P, P, P]
    v = f(
        raw.ctypes.data,
        len(keys),
        ind.ctypes.data,
        cols.ctypes.data,
        len(x),
        active.ctypes.data,
        len(pairs),
        pairs.ctypes.data,
        cap.ctypes.data,
        graph.ctypes.data,
        answer.ctypes.data,
        hits.ctypes.data,
    )
    require(v == 0, "solver")
    return graph, hits, answer


def cohort(d, name):
    x = []
    for j in range(1000):
        p = d / (name + ("." + str(j) if j else "") + ".points")
        if not p.exists():
            break
        x.append(decode(p.read_bytes(), b"POINTS2"))
    return np.vstack(x)[:, :667]


def run(z, root):
    t = time.process_time()
    keys = extract([root / "issued"])
    raw = np.array(columns(*data(root / "issued/source.pb")), np.uint8)
    keys.update({(int(i),): 0 for i in np.flatnonzero(raw.max(1))})
    witness = json.loads((HERE / "reversals_dual_witness.json").read_text())
    pairs = list(dict.fromkeys(tuple(x) for group in witness for x in group))
    print("start", len(keys), len(pairs), time.process_time() - t, flush=True)
    for name in ["live", "remaining"]:
        x = cohort(root, name)
        graph, hits, answer = run_cpp(raw, keys, x, pairs, z / "transfer.so")
        ids = np.flatnonzero(hits)
        rows = {int(i): [pairs[j] for j in answer[i, : hits[i]]] for i in ids}
        (z / (name + ".json")).write_text(json.dumps(rows))
        np.savez(
            z / (name + ".npz"), graph=graph, hits=hits, answer=answer, pairs=pairs
        )
        print(
            name,
            len(x),
            len(ids),
            time.process_time() - t,
            ids[:30].tolist(),
            flush=True,
        )


if __name__ == "__main__":
    run(Path(os.environ["Z"]), Path(os.environ["J"]) / "branch")
