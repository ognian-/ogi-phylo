"""Recheck the native path rows, enumerate E0–4 and replay the final class packs."""

import argparse
import json
import sys
from pathlib import Path
from subprocess import run
from tempfile import TemporaryDirectory

from construct_records import require
from futures_layers import anchor
from horizons_growth_verify import replay, unique
from reach_records import columns, data
from reversals_branch_after import partitions
from reversals_dual_verify import extract

HERE = Path(__file__).resolve().parent


def verify(bundle, binary, work):
    basis = work / "site629.txt"
    anchor(bundle, basis)
    small = work / "layers.so"
    quad = work / "quad.so"
    flags = ["g++", "-std=c++20", "-O3", "-shared", "-fPIC"]
    run(
        [
            *flags,
            HERE / "futures_branch.cpp",
            HERE / "repairs_branch_moves.cpp",
            "-o",
            small,
        ],
        check=True,
    )
    run([*flags, HERE / "reversals_branch.cpp", "-o", quad], check=True)
    # Native verification is mandatory before using the projected rows.
    # No cached matrix or historical survivor list is an input.
    run(
        [
            sys.executable,
            "-Bu",
            HERE / "reversals_branch.py",
            binary,
            quad,
            small,
            bundle,
            basis,
            work / "layer",
        ],
        check=True,
    )
    result = json.loads((work / "layer.json").read_bytes())
    require(
        result["E01"] == result["E2"]["count"] == result["E3"]["count"] == 0
        and result["E4"]["stats"][0] == 100_290_905
        and result["E4"]["count"] == 6,
        "unexpected screen",
    )
    # The class checker uses opaque IDs. Bind each trace to its exact
    # freshly enumerated, normalized multiset of increases and decreases.
    ids = json.loads((bundle / "ids.json").read_bytes())
    proofs = json.loads((bundle / "classes.json").read_bytes(), object_pairs_hook=unique)
    moves = result["E4"]["moves"]
    require(len(ids) == len(set(ids)) == len(moves) == 6, "class proof IDs")
    raw = columns(*data(bundle / "source.pb"))
    basis = list(map(int, basis.read_text().split()))
    candidates = []
    for move in moves:
        x = basis.copy()
        for i, site in enumerate(move):
            x[site] += 1 if i < 4 else -1
        require(len(move) == 9 and sum(x) == 253 and min(x) >= 0, "assignment")
        candidates.append(x)
    initial = partitions(raw, extract([bundle]), candidates)
    for i, x, labels in zip(ids, candidates, initial, strict=True):
        trace = proofs[str(i)]
        print("E4", i, len(trace), "steps", replay(raw, x, labels, trace), "pairs")
    print("All 628 trees require E >= 5 relative to the verified 629 anchor.")


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("bundle", type=Path)
    cli.add_argument("binary", type=Path)
    a = cli.parse_args()
    with TemporaryDirectory() as work:
        verify(a.bundle.resolve(), a.binary.resolve(), Path(work))
