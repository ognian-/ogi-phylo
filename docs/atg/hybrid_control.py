"""Verify the exact d3 packing optimum before adding the rounded rows."""

import argparse
import json
from fractions import Fraction as Q
from pathlib import Path

from hybrid import ARCHIVE, HERE, Ledger, exact


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--archive", type=Path, default=ARCHIVE)
    args = parser.parse_args()
    ledger = Ledger("d3", args.archive)
    control = json.loads((HERE / "hybrid-control.json").read_text())["d3"]
    selected = ledger.decode(control["terms"], allow_round=False)
    packed = exact(ledger.base, selected)[0]
    assert packed == Q(control["total"])

    # The unrounded bank contains the entire native slate and all localized
    # incidence proposals retained from the separation passes.
    full = ledger.decode(
        control["terms"] + [["m", v, 1, 1] for v in control["unused"]],
        allow_round=False,
    )
    rows = ledger.rows.copy()
    rows.update({k: (r, z) for k, (r, z, _) in full.items()})
    assert len(rows) == 5131
    x = {}
    for key, n, d in control["prices"]:
        k = key if type(key) is int else tuple(key)
        assert k not in x and n > 0 and d > 0
        x[k] = Q(n, d)
    for row, rhs in rows.values():
        assert sum(c * x.get(v, 0) for v, c in row.items()) >= rhs
    upper = ledger.base + sum(v for k, v in x.items() if type(k) is int)
    assert upper == packed

    # All rows in the stronger proof, including ingredients of integer cuts,
    # are valid in this same bank or explicitly rounded from its rows.
    after = json.loads((HERE / "hybrid.json").read_text())["d3"]
    improved = exact(ledger.base, ledger.decode(after["terms"]))[0]
    assert improved == Q(after["total"]) and upper <= 7857 < improved
    for kind, idx, _, _ in after["terms"]:
        terms = idx[1] if kind == "g" else [(kind, idx, 1)]
        for t, i, _ in terms:
            for k, (r, z, _) in ledger.decode(
                [[t, i, 1, 1]], allow_round=False
            ).items():
                assert rows[k][0] == r and rows[k][1] >= z
    print(
        f"d3 {len(rows)} rows, LP optimum {upper}, rounded-row certificate {improved}"
    )


if __name__ == "__main__":
    main()
