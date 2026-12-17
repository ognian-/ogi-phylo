"""Show a published proof's actual rows and a matching point coexist on a bank."""

import argparse
from pathlib import Path

import numpy as np
from active_parity import inputs
from bundles_integer import problem
from bundles_integer_audit import evaluate, reconstruct
from construct_records import encode, require, sha
from construct_records_bank import decode


def transfer(prefix, proof, points, out, screen=False):
    bank, *_ = problem(out.parent, prefix)
    source = inputs(out.resolve().parents[2]) / "source.pb"
    require(
        sha(source.read_bytes()) == sha((proof / "source.pb").read_bytes()), "source"
    )
    header, rows, tree, n = reconstruct(source, proof / "proof.txt")
    require(
        bank.columns == n
        and bank.sites == header["sites"]
        and bank.base == header["distinct_floor"],
        "coordinates",
    )
    evaluate(header, rows, tree, n)
    # A deterministic fingerprint only filters candidates. Compare each
    # surviving row, including signed occurrence coefficients, exactly.
    key = np.random.default_rng(625).integers(1, 10**8, n, dtype=np.int64)
    hashes = bank.rows @ key
    permutation = np.argsort(hashes)
    keys = hashes[permutation]
    indices = {}
    for i, (wanted, rhs) in enumerate(rows):
        h = sum(int(key[j]) * v for j, v in wanted.items())
        for j in permutation[keys.searchsorted(h) : keys.searchsorted(h, side="right")]:
            if bank.rhs[j] < rhs:
                continue
            a, z = bank.rows.indptr[j : j + 2]
            got = dict(zip(bank.rows.indices[a:z], bank.rows.data[a:z], strict=True))
            if got == wanted:
                indices[i] = int(j)
                break
    p = decode(points.read_bytes(), b"POINTS2")
    value = bank.objective(p)
    missed = (bank.evaluate(p) < 0).sum(axis=0)
    report = {
        "prefix": str(prefix),
        "lower": header["lower_bound"],
        "proof": sha((proof / "proof.txt").read_bytes()),
        "columns": bank.columns,
        "system": len(bank.rhs),
        "required": len(rows),
        "found": len(indices),
        "points": sha(points.read_bytes()),
        "costs": value.tolist(),
        "missed": missed.tolist(),
        "matching": int(((missed == 0) & (value == header["lower_bound"])).sum()),
    }
    print(report, flush=True)
    report["exact_rows"] = [[i, j] for i, j in indices.items()]
    out.write_bytes(encode(report))
    require(len(indices) == len(rows), "a required inequality is absent")
    require(screen or report["matching"] > 0, "all supplied points were excluded")


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    for name in ("prefix", "proof", "points", "out"):
        cli.add_argument(name, type=Path)
    cli.add_argument(
        "--screen", action="store_true", help="Allow all supplied points to be excluded"
    )
    transfer(**vars(cli.parse_args()))
