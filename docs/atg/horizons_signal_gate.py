"""Rapid transfer screen on all issued higher-distance vectors."""

import ctypes
from argparse import ArgumentParser
from pathlib import Path
from time import process_time

import numpy as np
from horizons_branch_roster import domain
from horizons_signal_setup import BEFORE, sources
from repairs_signal import require
from reversals_growth_paths import prepare, probe


def study(root, mode):
    d = root / "signal"
    old = root.parent / BEFORE
    raw, base, _prices, keys = sources(root)
    M, W = prepare(keys, raw)
    f = ctypes.CDLL(str(d / "gate.so")).screen
    f.argtypes = [ctypes.c_void_p] * 3 + [ctypes.c_int, ctypes.c_void_p]
    f.restype = ctypes.c_int
    if mode == "all":
        pay = domain(old / "branch")[:, :667] + base
    else:
        pay = (
            np.loadtxt(root / "branch" / mode, skiprows=1, ndmin=2, dtype=int)[:, :667]
            + base
        )
    require((pay.sum(1) == 628).all(), "price")
    dna = np.ascontiguousarray(raw, dtype=np.int32)
    answer = np.zeros((len(pay), 7), np.int32)
    start = process_time()
    for i in range(0, len(pay), 64):
        cap = np.ascontiguousarray(pay[i : i + 64], dtype=np.int32)
        labels, _ = probe(old / "growth/paths.so", M, W, cap, [[0, 1]], raw, True)
        require(
            f(
                labels.ctypes.data,
                cap.ctypes.data,
                dna.ctypes.data,
                len(cap),
                answer[i:].ctypes.data,
            ),
            "labels",
        )
        if i % 256 == 0 or i + 64 >= len(pay):
            print(
                mode,
                i + len(cap),
                (answer[:, 0] > 0).sum(),
                round(process_time() - start, 3),
                flush=True,
            )
    np.savetxt(d / f"{mode}.gate", answer, fmt="%d")


if __name__ == "__main__":
    cli = ArgumentParser()
    cli.add_argument("root", type=Path)
    cli.add_argument("mode", nargs="+")
    a = cli.parse_args()
    for mode in a.mode:
        study(a.root, mode)
