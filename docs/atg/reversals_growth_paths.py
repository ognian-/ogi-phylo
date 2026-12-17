"""Cross-check alternating disjoint mutation paths with independent label propagation."""

import ctypes
import json
from argparse import ArgumentParser
from pathlib import Path

import numpy as np
from construct_records import require
from reversals_growth import observations
from stitches_growth_grade import chunks


def prepare(keys, raw):
    n = len(keys)
    packed = np.zeros((n, 65), np.int32)
    words = np.zeros((n, 298), np.int32)
    for i, (s, b) in enumerate(keys.items()):
        packed[i, : len(s) + 1] = [len(s), *s]
        packed[i, -1] = b
        ids = {}
        words[i] = [
            ids.setdefault(v, j)
            for j, v in enumerate(zip(*(raw[c].tolist() for c in s)))
        ]
    return packed, words


def probe(lib, packed, words, costs, targets, obs, retain=False):
    packed = np.ascontiguousarray(packed, np.int32)
    words = np.ascontiguousarray(words, np.int32)
    x = np.ascontiguousarray(costs, np.int32)
    targets = np.ascontiguousarray(targets, np.int32)
    obs = np.ascontiguousarray(obs, np.uint8)
    require(
        packed.shape == (len(words), 65) and words.shape == (len(packed), 298), "shape"
    )
    require(
        x.shape == (len(costs), 667)
        and targets.shape == (len(targets), 2)
        and obs.shape == (667, 298),
        "panels",
    )
    I, P = ctypes.c_int, ctypes.c_void_p
    fn = ctypes.CDLL(str(lib.resolve())).propagate_labels
    fn.restype = I
    fn.argtypes = [P, P, I, P, I, P, I, P, P, P]
    history = np.zeros((len(x), 667, 298), np.int32) if retain else None
    gaps = np.zeros((len(x), len(targets), 298), np.int32)
    require(
        fn(
            packed.ctypes.data,
            words.ctypes.data,
            len(words),
            x.ctypes.data,
            len(x),
            targets.ctypes.data,
            len(targets),
            obs.ctypes.data,
            None if history is None else history.ctypes.data,
            gaps.ctypes.data,
        ),
        "path kernel",
    )
    return history, gaps


def resolve(gaps, targets):
    m = gaps[:, :, targets[:, 0]] == gaps[:, :, targets[:, 1]]
    both = m | m.transpose(0, 2, 1)
    return both


def setup(a):
    rows = json.loads((a.new / "dual/premises").read_text())
    raw = observations(a.prev / "split/final/source.pb")
    caps = np.array([len(set(s)) - 1 for s in raw])
    keys = {(int(j),): int(caps[j]) for j in np.flatnonzero(caps)}
    keys.update({tuple(s): int(b + caps[s].sum()) for s, b in rows})
    x = (
        np.vstack(
            [
                chunks(a.prev / "branch/d3")[[52, 223, 229]],
                chunks(a.new / "branch/full"),
            ]
        )[:, :667]
        + caps
    )
    targets = np.vstack(
        [
            json.loads((a.new / f"dual/proof{i}.json").read_text())["pairs"]
            for i in range(3)
        ]
    )
    return keys, raw, x, targets


def run(a):
    keys, raw, x, targets = setup(a)
    M, W = prepare(keys, raw)
    n = 1 + (W == np.arange(298)).sum(axis=1) - 1
    h = M[:, -1] + 1 - n
    print("heights", np.unique(h, return_counts=True), flush=True)
    for level in [999, 1, 0]:
        use = h <= level
        missed = []
        for i in range(0, len(x), 10):
            hist, gaps = probe(a.lib, M[use], W[use], x[i : i + 10], targets, raw, True)
            pairs = resolve(gaps, targets)
            missed.extend(
                [
                    [
                        int(
                            (
                                np.triu(
                                    ~g[12 * j : 12 * (j + 1), 12 * j : 12 * (j + 1)], 1
                                )
                            ).sum()
                        )
                        for j in range(3)
                    ]
                    for g in pairs
                ]
            )
            if not i:
                np.savez(
                    a.out / f"level{level}.npz",
                    history=hist[:3],
                    gaps=gaps[:3],
                    pairs=pairs[:3],
                    x=x[:3],
                )
                print("E3", level, missed[:3], flush=True)
        status = np.min(missed, axis=1)
        good = (x[:, 542] < 12) & (status == 0)
        print(
            "E4",
            level,
            good[3:].sum(),
            np.unique(x[3:, 542], return_counts=True),
            flush=True,
        )
        (a.out / f"level{level}.json").write_text(
            json.dumps({"good": np.flatnonzero(good[3:]).tolist(), "missed": missed})
        )


if __name__ == "__main__":
    cli = ArgumentParser(description=__doc__)
    for name in ["prev", "new", "lib", "out"]:
        cli.add_argument(name, type=Path)
    run(cli.parse_args())
