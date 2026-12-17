"""Rebuild a fixed-cost d10 challenge by projecting out agreed coordinates."""

import warnings
from time import monotonic

import active_parity as ap
import construct_records_bank as banks
import memory_parity_merge as wire
import numpy as np
from active_parity_survivor import strengthen
from foundry_parity import load
from scipy.optimize import Bounds, LinearConstraint, milp


def project(full, lo, hi):
    """Keep distinct nontrivial residual rows for increments over lo."""
    wire.require(
        lo.shape == hi.shape == (full.columns,)
        and lo.dtype == hi.dtype == np.int64
        and (hi >= lo).all(),
        "integer box",
    )
    slack = full.evaluate(lo[None, :])[:, 0]
    full.evaluate(hi[None, :])
    free = np.flatnonzero(hi > lo)
    width = hi[free] - lo[free]
    rows = full.rows[:, free]
    needed = np.flatnonzero(-slack > rows.minimum(0) @ width)
    # Include the residual RHS in the key. Rows agreeing on the free
    # coefficients need not agree on the coordinates fixed at lo.
    raw = np.column_stack([rows[needed].toarray(), -slack[needed]])
    return free, len(needed), np.unique(raw, axis=0)


def scan(a):
    t = monotonic()
    s, d = load(a, a.label)
    labels = strengthen(s)
    b = s.bank
    full = banks.Bank(b.sites, b.base, s.A, s.B, b.labels)
    p = banks.decode((s.q / (a.reference + ".point")).read_bytes(), b"POINTS2")[0]
    wire.require(full.objective(p[None, :])[0] == 622, "reference cost")
    if (full.evaluate(p[None, :]) >= 0).all():
        pt = p
    else:
        lo = np.floor(d["x"] + 1e-6).astype(np.int64)
        hi = np.ceil(d["x"] - 1e-6).astype(np.int64)
        free, count, raw = project(full, lo, hi)
        print(
            "adjacent",
            len(free),
            count,
            len(raw),
            round(monotonic() - t, 2),
            flush=True,
        )
        if not len(free):
            print("no free coordinates")
            return
        shift = 622 - b.base - lo[: b.sites].sum()
        # Linearize distance to the prior point inside this binary box.
        ref = p[free] - lo[free]
        cost = (free < b.sites).astype(float)
        with warnings.catch_warnings():
            warnings.filterwarnings("ignore", message="Unrecognized options detected.*")
            result = milp(
                1 - 2 * ref,
                integrality=1,
                bounds=Bounds(np.zeros(len(free)), hi[free] - lo[free]),
                constraints=[
                    LinearConstraint(raw[:, :-1], raw[:, -1], np.inf),
                    LinearConstraint(cost, shift, shift),
                ],
                options={"threads": 1, "time_limit": a.seconds, "node_limit": 500},
            )
        print("solve", result.status, result.fun, round(monotonic() - t, 2), flush=True)
        if result.x is None:
            return
        pt = lo.copy()
        pt[free] += np.rint(result.x).astype(np.int64)
    wire.require(full.verify(pt[None, :])[0] == 622, "repair cost")
    print(
        "survives",
        len(s.B),
        622,
        np.flatnonzero(pt - p),
        [(k, int(pt[i])) for k, i in labels.items() if pt[i]],
        flush=True,
    )
    (s.q / f"{a.label}-622.point").write_bytes(banks.wire(pt[None, :]))


if __name__ == "__main__":
    cli = ap.args(__doc__)
    cli.add_argument("label", default="cross", nargs="?")
    cli.add_argument("--reference", default="rescue-11-622")
    cli.add_argument("--seconds", type=float, default=30)
    scan(cli.parse_args())
