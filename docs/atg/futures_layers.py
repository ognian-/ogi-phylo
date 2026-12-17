"""Recheck the 629 anchor, three native receipts and the complete E<=3 claim."""

import argparse
from collections import Counter
from pathlib import Path
from subprocess import run
from tempfile import TemporaryDirectory

from cursors_signal import Forest, parse_tree, require
from frontier_actions import digest
from stitches_branch import read

HERE = Path(__file__).resolve().parent
ANCHOR = "402ade4d15f1a54f4c9c6cd8e7f2f15fc9f6769597f6517fc062bea855a6ed01"


def anchor(folder, path):
    f = Forest(folder)
    require(f.literal == f.start == 629, "reference cost")
    require(
        f.reference == f.graph.reference and f.obs == parse_tree(f.graph)[0],
        "changed sample",
    )
    # The binary refinement and the literal tree have equal total cost.
    # Since each refined site can only improve, they agree site by site.
    n = len(f.reference)
    observed = [{v} for v in f.reference]
    for changes in f.obs.values():
        for site, bit in changes:
            observed[site - 1].add(b"ACGT"[bit.bit_length() - 1])
    cost = Counter(site - 1 for _, _, _, edits in f.raw.edges for site, _ in edits)
    values = [cost[i] - (len(states) - 1) for i, states in enumerate(observed)]
    require(n == 667 and min(values) >= 0 and sum(values) == 254, "site costs")
    path.write_text(" ".join(map(str, values)) + "\n")
    require(digest(path) == ANCHOR, "different 629 anchor")


def verify(bundle, binary, out):
    import sys

    def execute(tool, *args):
        run([sys.executable, "-B", HERE / tool, *args, "--binary", binary], check=True)

    tree = bundle / "final"
    basis = out / "site629.txt"
    anchor(tree, basis)
    lib = out / "layers.so"
    run(
        [
            "g++",
            "-std=c++20",
            "-O3",
            "-shared",
            "-fPIC",
            HERE / "futures_branch.cpp",
            HERE / "repairs_branch_moves.cpp",
            "-o",
            lib,
        ],
        check=True,
    )
    execute("futures_branch_native.py", lib, tree, basis, out / "final", "--triples")
    first = read(out / "final.json")
    triples = read(out / "final.triples")
    require(
        (first["stats"][0], triples["stats"][0], triples["triples"])
        == (222778, 49679494, 9),
        "domain or coverage changed",
    )
    execute(
        "futures_branch_join.py",
        out,
        tree,
        out / "compact",
        bundle / "fiberproof",
        bundle / "fiberproof2",
        "--anchor",
        basis,
    )
    require(
        (out / "compact.json").read_bytes() == (bundle / "compact.json").read_bytes(),
        "supplement audit changed",
    )
    moves = read(out / "compact.json")["moves"]
    require(len(moves) == 3, "different residual")
    for row in moves:
        print(
            "increase", [k + 1 for k in row[:3]], "decrease", [k + 1 for k in row[3:]]
        )


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("bundle", type=Path)
    cli.add_argument("binary", type=Path)
    opts = cli.parse_args()
    with TemporaryDirectory() as work:
        verify(opts.bundle.resolve(), opts.binary.resolve(), Path(work))
