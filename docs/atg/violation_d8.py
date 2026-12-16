"""Reconstruct the zero violation columns and the hidden parity information on d8."""

import argparse
import io
import json
from pathlib import Path

import numpy as np
import reach_records as rr

PINS = [
    "cb0c4e0d30b73d99a8699199df92f296defd00964bc0d58de9eeb4de63127ea9",
    "5a6b9f41db904ff89b1eb342ca170e4ae7ed4febfbfa34db233505c1a4da3c36",
]


def check(q):
    folder = q / "records"
    path = folder / "replay/augmented.txt"
    header = rr.read(
        path, "e651ba5bc880d88bbb7b91a32d3ebd2348d825bd3496e72cae0e42e5aa9c9a2b"
    )
    bank = rr.banks.load(path)
    raw = np.stack(
        [
            np.load(io.BytesIO(rr.read(folder / f"pr{i}.npy", pin)), allow_pickle=False)
            for i, pin in enumerate(PINS)
        ]
    )
    points = np.rint(2 * raw).astype(np.int64)
    rr.require(
        np.max(abs(points - 2 * raw)) < 1e-8
        and np.min(points) >= 0
        and points.max() < 1000,
        "half-grid",
    )
    rr.require(np.any(points[0] != points[1]), "duplicate probes")
    rr.require(
        np.all(2 * bank.base + points[:, : bank.sites].sum(axis=1) == 4432), "objective"
    )
    # Verify both half-integral points exactly on the whole earlier pool.
    pool = {
        tuple(k): b
        for k, b in json.loads(
            rr.read(folder / "reproduction/candidates.json", rr.POOL)
        )
    }
    base = folder / "replay/staged.txt"
    rr.read(base, rr.STAGED)
    full = rr.extend(rr.banks.load(base), pool)
    for b in (bank, full):
        rr.require(
            int(abs(b.rows.data).max()) * b.columns * int(points.max())
            + 2 * int(b.rhs.max())
            < 2**63,
            "overflow",
        )
    rr.require((full.rows @ points.T >= 2 * full.rhs[:, None]).all(), "pool violation")
    raw = header.splitlines()
    tag, d, k, *pairs = raw[-1].split()
    ids = list(map(int, pairs[::2]))
    rr.require(
        (tag, d, k) == (b"K", b"2", b"138")
        and pairs[1::2] == [b"1"] * 138
        and len(ids) == 138
        and max(ids) < 5306,
        "recipe",
    )
    coeffs, debit = rr.rounded(bank, ids)
    rr.require(
        raw[len(bank.rhs)].decode() == rr.record(coeffs, debit) and debit == 517,
        "wrong integer row",
    )
    residual = bank.rows @ points.T - 2 * bank.rhs[:, None]
    rr.require(
        residual.shape == (5307, 2)
        and (residual[:-1] >= 0).all()
        and (residual[-1] == -1).all(),
        "last cut",
    )
    rr.require((residual[ids] == 0).all(), "loose ingredient")
    print(
        "Two exact half-integral covers at 2216 satisfy all",
        len(full.rhs),
        "preselection rows",
    )
    print(
        "Violations before rounding", [int(x) for x in (residual[:-1] < 0).sum(axis=0)]
    )
    print(
        "Tight among retained rows", [int(x) for x in (residual[:-1] == 0).sum(axis=0)]
    )
    print(
        len(ids),
        "ingredients tight on both. Rebuilt parity row activity 516.5, debit",
        debit,
    )


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("archive", type=Path)
    check(cli.parse_args().archive)
