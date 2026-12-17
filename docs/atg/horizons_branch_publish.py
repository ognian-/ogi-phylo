"""Preserve paid rows and add complementary integer and dual probes."""

from argparse import ArgumentParser
from pathlib import Path

import numpy as np
from construct_records import encode, require
from horizons_branch_mask import wire
from horizons_branch_price import matrix
from horizons_branch_roster import domain
from stitches_branch import panel, read


def run(a):
    x = domain(a.old)
    allx = np.vstack(
        [panel([a.old / "live.points"]), x, panel([a.root / "search.points"])]
    )[:, :667]
    rows = read(a.root / "strong.json")
    old = read(a.root / "masked.json")
    before = len({(tuple(map(tuple, r["terms"])), r["rhs"]) for r in old})
    A, B = matrix(rows)
    bad = A @ allx.T < B[:, None]
    selected = list(read(a.root / "strong.info")["active"])
    lev = read(a.root / "roster.json")
    held = np.array(lev["late"] + lev["test"]) + 58
    want = bad.any(axis=0) & ~bad[:before].any(axis=0)
    want[held] = False
    want &= ~bad[selected].any(axis=0)
    while want.any():
        i = int(bad[:, want].sum(axis=1).argmax())
        require(i >= before and i not in selected, "cover")
        selected.append(i)
        want &= ~bad[i]
    # Preserve several distinct support compositions involving both sites
    # and additional 612-bearing operands on different charged coordinates.
    for joint in (True, False):
        ids = [
            i
            for i in range(before, len(rows))
            if 611 in dict(rows[i]["terms"])
            and (542 in dict(rows[i]["terms"])) == joint
        ]
        seen = set()
        for i in sorted(ids, key=lambda i: -int(bad[i].sum())):
            key = (
                rows[i]["site"],
                len(rows[i]["paths"]),
                tuple(rows[i]["supports"])[:1],
            )
            if key in seen:
                continue
            seen.add(key)
            if i not in selected:
                selected.append(i)
            if len(seen) >= 5:
                break
    unique = sorted(set(selected))
    require(min(unique) >= before, "old repeat")
    out = [rows[i] for i in unique]
    live = np.flatnonzero(~bad[list(range(before)) + unique, :58].any(axis=0))
    stats = {
        "ids": unique,
        "extra": len(unique),
        "live": live.tolist(),
        "additional": int(
            (
                ~bad[:before, 58:3634].any(axis=0) & bad[unique, 58:3634].any(axis=0)
            ).sum()
        ),
        "coupled": [
            i
            for i in unique
            if 542 in dict(rows[i]["terms"]) and 611 in dict(rows[i]["terms"])
        ],
    }
    print(stats)
    a.out.with_suffix(".json").write_bytes(encode(out))
    a.out.with_suffix(".info").write_bytes(encode(stats))
    a.out.with_suffix(".txt").write_text(
        "".join(
            f"topology_certify_hybrid S ordinal={i + 4997} " + wire(q) + "\n"
            for i, q in enumerate(out)
        )
    )


if __name__ == "__main__":
    cli = ArgumentParser(description=__doc__)
    for k in ("old", "root", "out"):
        cli.add_argument(k, type=Path)
    run(cli.parse_args())
