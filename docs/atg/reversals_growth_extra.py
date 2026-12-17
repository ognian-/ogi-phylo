"""Look for path conflicts using additional unit rows reconstructed from words."""

import ctypes
import json
from argparse import ArgumentParser
from pathlib import Path
from time import monotonic

import numpy as np
from active_parity_project import incidence
from construct_records import require
from reversals_growth_packing import clique, nearby
from reversals_growth_paths import prepare, probe, resolve, setup
from stitches_growth_grade import chunks


def regular(lib, packed, raw):
    I, P = ctypes.c_int, ctypes.c_void_p
    fn = ctypes.CDLL(str(lib.resolve())).pure
    fn.argtypes = [P, P, I, P]
    fn.restype = I
    words = np.zeros((len(packed), 298), np.int32)
    raw = np.ascontiguousarray(raw, np.uint8)
    require(
        packed.shape == (len(packed), 65)
        and packed.dtype == np.int32
        and packed.flags.c_contiguous,
        "supports",
    )
    require(raw.shape == (667, 298) and raw.max() <= 3, "observations")
    require(
        fn(packed.ctypes.data, raw.ctypes.data, len(packed), words.ctypes.data),
        "observation closure",
    )
    return words


def run(a):
    t = monotonic()
    keys, raw, _, targets = setup(a)
    M, W = prepare(keys, raw)
    if a.size:
        targets = nearby(raw, targets, a.size)
    x = chunks(a.input)[:, :667] + np.array([len(set(s)) - 1 for s in raw])
    skip = set()
    for f in a.skip:
        skip.update(map(int, json.loads(f.read_text())))
    selected = [i for i in range(len(x)) if i not in skip]
    d = np.load(a.data)
    rows = d["packed"]
    ids = []
    for i in range(0, len(rows), 4096):
        part = rows[i : i + 4096]
        inc = incidence([s[1 : 1 + s[0]] for s in part], 667)
        sl = inc @ x[selected].T - d["absolute"][i : i + len(part), None]
        ids.extend(i + int(j) for j in np.flatnonzero((sl == 0).any(1)))
    batch = np.ascontiguousarray(rows[ids], np.int32)
    batch[:, 64] = d["absolute"][ids]
    print("chosen", len(selected), len(batch), flush=True)
    words = regular(a.lib, batch, raw)
    M = np.vstack([M, batch])
    W = np.vstack([W, words])
    hits = {}
    for i in selected:
        _, gaps = probe(a.lib, M, W, x[i : i + 1], targets, raw)
        chosen, fuel = clique(resolve(gaps, targets)[0], int(x[i, 542]) + 1, 1500)
        if chosen:
            hits[i] = [542, targets[chosen].tolist()]
            a.out.write_text(json.dumps(hits))
        print(i, len(hits), fuel, round(monotonic() - t, 1), flush=True)
    a.out.write_text(json.dumps(hits))


if __name__ == "__main__":
    cli = ArgumentParser(description=__doc__)
    for name in ["prev", "new", "lib", "input", "data", "out"]:
        cli.add_argument(name, type=Path)
    cli.add_argument("--size", type=int, default=5)
    cli.add_argument("--skip", type=Path, nargs="*", default=[])
    run(cli.parse_args())
