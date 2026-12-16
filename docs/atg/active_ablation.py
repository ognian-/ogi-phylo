"""Refit subsets of the exploratory d10 union. Optionally verify a reduced proof."""

import argparse
import csv
from pathlib import Path
from types import SimpleNamespace

import active_parity as ap
import active_parity_union as union
import construct_records_bank as banks
import numpy as np
from active_parity_project import Study
from memory_parity_merge import require


def ablate(root, replay=None):
    q = root / "parity/retest-follow"
    s = Study(SimpleNamespace(results=root.parent, work=q))
    state = s.resume("follow-fit")
    b = s.bank
    active = state["active"][state["y"] > 1e-9]
    old = s.B.copy()
    n = len(old)
    union.load(s, root / "connect/extend")
    points = np.vstack(
        [
            banks.decode((q / path).read_bytes(), b"POINTS2")
            for path in ("floor-620.point", "follow-2-620.point")
        ]
    )
    complete = banks.Bank(b.sites, b.base, s.A, s.B, b.labels)
    miss = complete.evaluate(points) < 0
    require(
        points.shape[0] == 2
        and not np.array_equal(*points)
        and (complete.objective(points) == 620).all()
        and n == 145703
        and len(s.B) == 154843
        and np.count_nonzero(s.B[:n] > old) == 2526
        and (s.B[:n] >= old).all(),
        "unexpected d10 union",
    )
    new = np.arange(len(s.B)) >= n
    changed = new.copy()
    changed[:n] = s.B[:n] > old
    for name, take in [
        ("offline", np.zeros_like(new)),
        ("raises", ~new),
        ("new", new),
        ("violates_replacement", miss[:, 1]),
        ("violates_either", miss.any(axis=1)),
        ("violates_neither", ~miss.any(axis=1)),
        ("all", changed),
    ]:
        selected = changed & take
        keep = ~new | selected
        rhs = s.B[keep].copy()
        rhs[:n] = np.where(selected[:n], s.B[:n], old)
        # Keep all old rows in order. This preserves the same starting basis pool.
        value, _, y, subset = ap.restore(b, s.A[keep], rhs, active.copy())
        ids = np.flatnonzero(keep)[subset]
        paid = ids[y > 1e-9]
        if replay and name == "violates_replacement":
            # Use original ordinals for certificate export. Only selected new
            # rows enter the fit. Do not upgrade any old primitive or cut.
            require(not selected[:n].any(), "unexpected old violation")
            costs = s.B.copy()
            costs[:n] = old
            ap.publish(
                replay, "replacement-621", s.path, costs, ids, y, extras=s.extras
            )
        yield {
            "arm": name,
            "raises": selected[:n].sum(),
            "added": selected[n:].sum(),
            "paid": len(paid),
            "paid_new": new[paid].sum(),
            "paid_new_neither": (new[paid] & ~miss[paid].any(axis=1)).sum(),
            "numerical_lp": f"{value:.8f}",
        }


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("archive", type=Path)
    parser.add_argument("out", type=Path)
    parser.add_argument(
        "--verify",
        type=Path,
        metavar="LARCH3",
        help="also export and verify replacement-621 beside the table",
    )
    args = parser.parse_args()
    root = args.archive.resolve()
    replay = (
        SimpleNamespace(
            work=args.out.resolve().parent, results=root.parent, binary=args.verify
        )
        if args.verify
        else None
    )
    rows = list(ablate(root, replay))
    with args.out.open("w") as f:
        writer = csv.DictWriter(
            f, fieldnames=rows[0], delimiter="\t", lineterminator="\n"
        )
        writer.writeheader()
        writer.writerows(rows)
