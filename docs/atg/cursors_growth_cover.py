"""Find a minimum witness cover and append the selected claims to a checked prior."""

import argparse
import json
from functools import cache
from pathlib import Path

import numpy as np
from active_parity_project import incidence
from alternatives_cover_replay import audit
from construct_records import require
from construct_records_bank import decode


def minimum(profiles, goal):
    allowed = sorted(profiles)

    @cache
    def visit(rest):
        if not rest:
            return ()
        i = rest & (-rest)
        options = [(a, *visit(rest & ~a)) for a in allowed if a & i]
        require(options, "uncovered witness")
        return min(options, key=lambda k: (len(k), k))

    return visit(goal)


def solve(a):
    rows = {}
    pts = decode(a.points[0].read_bytes(), b"POINTS2")
    goal = (1 << len(pts)) - 1
    masks = {}
    for path in a.menus:
        menu = json.loads(path.read_text())
        mat = incidence([k for k, v in menu], 667)
        hit = mat @ pts[:, :667].T < np.array([v for k, v in menu])[:, None]
        packed = np.packbits(hit, axis=1, bitorder="little")
        for (row, rhs), data in zip(menu, packed, strict=True):
            key = tuple(row)
            require(rows.setdefault(key, rhs) == rhs, "duplicate offer")
            mask = int.from_bytes(data.tobytes(), "little")
            if not mask:
                continue
            val = len(key), key, rhs
            masks[mask] = min(masks.get(mask, val), val)
        print(path.name, len(menu), int(hit.any(axis=0).sum()), len(masks))
    winners = minimum(masks, goal)
    selected = [[masks[key][1], masks[key][2]] for key in winners]
    print(
        "cover",
        len(rows),
        len(masks),
        len(winners),
        [key.bit_count() for key in winners],
        flush=True,
    )
    file = a.work / "minimal-screen.json"
    file.write_text(json.dumps(selected))
    a.menus = [file]
    a.challenger = None
    audit(a)


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("work", type=Path)
    cli.add_argument("base", type=Path)
    cli.add_argument("binary", type=Path)
    cli.add_argument("--menus", nargs="+", required=True, type=Path)
    cli.add_argument("--points", nargs="+", required=True, type=Path)
    solve(cli.parse_args())
