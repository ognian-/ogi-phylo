"""Cross-check compact maps and signed split arithmetic for the d10 receipts."""

import argparse
import json
from copy import deepcopy
from fractions import Fraction
from pathlib import Path

import construct_records_bank as banks
from bundles_integer_audit import evaluate, reconstruct
from construct_records import require


def check(root, name):
    p = root / name
    h, rows, tree, columns = reconstruct(p / "source.pb", p / "proof.txt")
    bank = banks.load(p / "bank.txt")
    require(len(rows) == len(bank.rhs) and columns == bank.columns, "matrix dimensions")
    for i, (coeff, debit) in enumerate(rows):
        j, k = bank.rows.indptr[i : i + 2]
        want = dict(zip(bank.rows.indices[j:k], bank.rows.data[j:k], strict=True))
        require(coeff == want and debit == bank.rhs[i], f"original coordinates {i}")
    leaves = evaluate(h, rows, tree, columns)
    wanted = json.loads((root / (name + "-bounds.json")).read_bytes())
    for actual, expected in zip(leaves, wanted, strict=True):
        require(
            actual["route"] == expected["route"]
            and Fraction(actual["bound"]) == Fraction(expected["n"], expected["d"]),
            "leaf charge",
        )

    def reject(alternative):
        try:
            evaluate(h, rows, alternative, columns)
        except ValueError:
            return
        raise ValueError("Invalid tree accepted")

    reject(tree[:-1])
    reject(tree + [tree[-1]])
    weak = deepcopy(tree)
    weak[-1]["d"] *= 10000
    reject(weak)
    if len(tree) > 1:
        bad = deepcopy(tree)
        bad[0]["k"] = h["hybrid_lower"] - h["distinct_floor"] - 1
        reject(bad)
    print(
        name,
        len(rows),
        "checked rows,",
        len(leaves),
        "checked leaves and corruption checks passed",
    )


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("root", type=Path)
    cli.add_argument("names", nargs="*", default=["compact", "w4", "z"])
    args = cli.parse_args()
    for label in args.names:
        check(args.root, label)
