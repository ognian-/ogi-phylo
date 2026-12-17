"""Enumerate transfers using only rows reconstructed from a native d10 receipt."""

import argparse
from pathlib import Path

import bundles_integer_audit as audit
import numpy as np
from construct_records import encode, require, sha
from futures_branch_reduce import generate
from scipy import sparse
from stitches_branch import read
from stitches_branch_neighborhood import enumerate_once


def project(rows, n=667):
    # Forbid every operation that might price occurrences twice. Positive
    # occurrence coefficients make the entire row unavailable. Deleting any
    # nonpositive coefficient forms a valid relaxation for x,y >= 0.
    cols = []
    vals = []
    right = []
    offsets = [0]
    origins = []
    for i, (coeff, rhs) in enumerate(rows):
        if any(j >= n and v > 0 for j, v in coeff.items()):
            continue
        pos = sorted((int(j), int(v)) for j, v in coeff.items() if j < n and v > 0)
        if any(j < 0 or v > 255 for j, v in pos) or abs(rhs) >= 2**30:
            continue
        require(
            all(int(v) == v for v in coeff.values()) and int(rhs) == rhs,
            "scaled integral row",
        )
        cols.extend(j for j, v in pos)
        vals.extend(v for j, v in pos)
        right.append(rhs)
        offsets.append(len(vals))
        origins.append(i)
    return (
        sparse.csr_matrix(
            (np.array(vals, dtype=np.int64), cols, offsets), shape=(len(right), n)
        ),
        np.asarray(right, dtype=np.int64),
        np.array(origins),
    )


def run(a):
    proof = a.directory / "proof.txt"
    source = a.directory / "source.pb"
    if a.binary:
        v = audit.replay(a.directory, a.binary)
    else:
        v = read(a.directory / "replay.json")
    require(
        v["proof"] == sha(proof.read_bytes())
        and v["receipt"]["accepted"] == "1"
        and v["receipt"]["lower_bound"] == "628",
        "native replay",
    )
    h, rows, tree, n = audit.reconstruct(source, proof)
    leaves = audit.evaluate(h, rows, tree, n)
    require(h["distinct_floor"] == 375 and h["sites"] == 667, "d10")
    anchor = np.loadtxt(a.anchor, dtype=np.int64)
    require(
        anchor.shape == (667,) and int(anchor.sum()) == 254 and min(anchor) >= 0,
        "629 vector",
    )
    A, B, idx = project(rows)
    require((A @ anchor >= B).all(), "negative historical slack")
    print("verified", len(rows), len(leaves), "retained", len(B), flush=True)
    stats = {
        "proof": sha(proof.read_bytes()),
        "source": sha(source.read_bytes()),
        "anchor": sha(a.anchor.read_bytes()),
        "binary": v["binary"],
        "rows": len(rows),
        "retained": len(B),
        "leaves": len(leaves),
    }
    # Cancellation includes E=0 in this <=1 check.
    prev = enumerate_once(a.lib, A, B, anchor)
    print("E0 and E1", len(prev), flush=True)
    z, s, u = generate(a.lib, A, B, anchor, 2)
    print("E2", len(z), s, flush=True)
    stats.update(
        prior=len(prev),
        pairs=len(z),
        stats=s,
        adaptive=idx[u].tolist(),
        moves=z.tolist(),
    )
    a.out.with_suffix(".json").write_bytes(encode(stats))
    if a.triples:
        z, s, u = generate(a.lib, A, B, anchor, 3)
        print("E3", len(z), s, flush=True)
        a.out.with_suffix(".triples").write_bytes(
            encode(
                {
                    "triples": len(z),
                    "stats": s,
                    "adaptive": idx[u].tolist(),
                    "moves": z.tolist(),
                }
            )
        )


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    for k in ("lib", "directory", "anchor", "out"):
        cli.add_argument(k, type=Path)
    cli.add_argument("--binary", type=Path)
    cli.add_argument("--triples", action="store_true")
    run(cli.parse_args())
