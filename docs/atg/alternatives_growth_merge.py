"""Refit exact projection offers discovered in the independent proposal streams."""

import json
from pathlib import Path

from alternatives_growth import apply, base_cli, panel, state


def collect(s, paths):
    pool = {}
    for path in paths:
        for raw, v in json.loads(path.read_text()):
            if (
                not all(type(t) is int for t in raw)
                or len(raw) < 2
                or len(raw) > 32
                or min(raw) < 0
                or max(raw) >= s.bank.sites
                or sorted(set(raw)) != raw
                or type(v) is not int
                or v < 1
                or v > 1024
            ):
                raise ValueError("invalid projection shape")
            row = tuple(raw)
            pool[row] = max(pool.get(row, 0), v)
    idx = {v: i for i, v in s.keys.items()}
    active = {row: v for row, v in pool.items() if row not in idx or s.B[idx[row]] < v}
    lift = {idx[row] for row in active if row in idx}
    print("lift", len(lift), len(active), flush=True)
    # A stronger primitive may change parity in an old summed cut.
    # Preserve the old row and its recipes in that case, and log the omission.
    unsafe = set()
    for cut in s.cuts:
        changed = lift.intersection(cut)
        if changed:
            unsafe.update(changed)
    for i in unsafe:
        del active[s.keys[i]]
    if unsafe:
        print("skip cut ingredients", len(unsafe), flush=True)
    return active, pool


def run(a):
    s = state(a)
    pts = panel(s, a.points)
    offers, pool = collect(s, a.menus)
    return apply(s, a, pts, offers, pool)


if __name__ == "__main__":
    cli = base_cli(__doc__)
    cli.add_argument("--menus", nargs="+", type=Path, required=True)
    run(cli.parse_args())
