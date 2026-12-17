"""Reconstruct a d10 snapshot, screen named points and optionally replay paid support."""

from pathlib import Path

import active_parity as ap
import construct_records_bank as banks
import memory_parity_merge as wire
import numpy as np
from active_parity_survivor import strengthen
from bundles_connect_follow import resume
from foundry_parity_round import publish


def audit(s):
    """Check all coordinates including the signed occurrence rows."""
    n = s.extent
    before = s.B.copy()
    labels = strengthen(s)
    wire.require(np.array_equal(before, s.B), "inconsistent restored cut")
    _, prim, cuts = wire.parse(s.path)
    for row in s.cuts:
        wire.require(
            row
            and sorted(set(row)) == row
            and all(
                0 <= j < n and not len(prim) <= j < len(prim) + len(cuts) for j in row
            ),
            "not a primitive recipe",
        )
    wire.require(
        len(s.act) == len(s.y)
        and len(set(s.act)) == len(s.act)
        and np.all(s.act >= 0)
        and np.all(s.act < len(s.B)),
        "invalid active ordinals",
    )
    b = s.bank
    cost = (np.arange(b.columns) < b.sites).astype(float)
    wire.require(np.min(s.x) >= -1e-6 and np.min(s.y) >= -1e-6, "negative price")
    wire.require(
        np.min(s.A @ s.x - s.B) >= -1e-6 and np.min(cost - s.y @ s.A[s.act]) >= -1e-6,
        "numerically infeasible snapshot",
    )
    wire.require(abs(cost @ s.x - s.y @ s.B[s.act]) <= 1e-5, "wrong objective")
    print("screen", len(s.B), b.base + cost @ s.x, flush=True)
    full = banks.Bank(b.sites, b.base, s.A, s.B, b.labels)
    for path in s.a.points:
        pt = banks.decode(path.read_bytes(), b"POINTS2")
        wire.require(len(pt) == 1, "one point per file")
        slack = full.evaluate(pt)
        print(
            path.name,
            full.objective(pt)[0],
            [(i, int(pt[0, j])) for i, j in labels.items() if pt[0, j]],
            int(np.sum(slack < 0)),
            int(slack.min()),
            flush=True,
        )
    if s.a.output:
        publish(s, s.act, s.y, s.extent, s.cuts, s.a.output)


if __name__ == "__main__":
    cli = ap.args(__doc__)
    cli.add_argument("label")
    cli.add_argument("points", nargs="*", type=Path)
    cli.add_argument("--output")
    a = cli.parse_args()
    audit(resume(a, a.label))
