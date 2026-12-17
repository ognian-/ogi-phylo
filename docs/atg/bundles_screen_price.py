"""Measure incremental P7 effects against saved d10 LP and integer points."""

import argparse
import json
from collections import Counter
from pathlib import Path

import numpy as np
from bundles_screen import digest


def readpoint(path, size):
    tag, count, cols, *body = path.read_text().split()
    assert tag == "POINTS2" and int(count) == 1 and int(cols) == size == len(body)
    p = np.asarray(body, dtype=np.int64)
    assert p.min() >= 0 and p.max() < 2**32
    return p


def changed(directory):
    # Derive support and change from the replayed unit recipes. Count
    # row ordinals as the scheduler does, including repeated supports.
    before, after = directory / "input.bank", directory / "bank.txt"
    assert (
        digest(before)
        == json.loads((directory / "command.json").read_text())["inputs"]["input.bank"]
    )
    report = json.loads((directory / "result.json").read_text())
    assert digest(after) == report["bank_sha256"]
    updates = {}
    with before.open() as a, after.open() as b:
        h = a.readline()
        assert h == b.readline()
        tag, sites, cols, base, prim, cuts = h.split()
        assert tag == "BANK1" and (int(sites), int(cols), int(base)) == (667, 1441, 375)
        for i in range(int(prim) + int(cuts)):
            x, y = a.readline(), b.readline()
            if x == y:
                continue
            rx, old, *left = map(str, x.split())
            ry, new, *right = map(str, y.split())
            assert rx == ry == "R" and left == right and left[0] == "1"
            coords = tuple(map(int, left[2::2]))
            assert int(left[1]) == len(coords) <= 32 and all(
                v == "1" for v in left[3::2]
            )
            assert (
                len(coords) == len(set(coords))
                and min(coords) >= 0
                and max(coords) < int(sites)
            )
            assert int(new) > int(old)
            updates[i] = (coords, int(old), int(new))
        for i, (x, y) in enumerate(zip(a, b, strict=True)):
            if x == y:
                assert i not in updates
                continue
            assert i in updates
            r, old, new = updates[i]
            assert x.split()[1] in ("5", "6") and x.split()[2] == str(old)
            assert (
                y.split()[:3] == ["P", "7", str(new)] and x.split()[3:] == y.split()[3:]
            )
            assert tuple(int(k) - 1 for k in y.split()[4::2]) == r
    assert len(updates) == report["network_raised"]
    assert sum(new - old for r, old, new in updates.values()) == report["network_extra"]
    return updates


def main(args):
    f = args.foundry / "parity"
    points = {
        "join": f / "join-623.point",
        "native": f / "native-623.point",
        "challenge": args.connect / "challenge.point",
    }
    lp = {"join_lp": f / "join-round.npz", "f2_lp": args.connect / "f2-round.npz"}
    paths = {**points, **lp}
    vectors = {k: readpoint(v, 1441) for k, v in points.items()}
    for k, v in lp.items():
        vectors[k] = np.load(v)["x"]
    changes = {p.name: changed(p) for p in args.directories}
    for arm, updates in changes.items():
        print(
            arm,
            "ordinals",
            len(updates),
            "widths",
            sorted(Counter(len(r) for r, _, _ in updates.values()).items()),
        )
        for key, x in vectors.items():
            prices = np.array([x[list(r)].sum() for r, _, _ in updates.values()])
            slack = prices - np.array([new for _, _, new in updates.values()])
            orig = prices - np.array([old for _, old, _ in updates.values()])
            assert x.shape == (1441,) and np.all(np.isfinite(x))
            eps = 0 if key in points else 1e-7
            print(
                arm,
                key,
                digest(paths[key]),
                float(375 + x[:667].sum()),
                "initial_tight",
                int(sum(abs(orig) <= eps)),
                "final_tight",
                int(sum(abs(slack) <= eps)),
                "final_negative",
                int(sum(slack < -eps)),
                "worst",
                float(min(slack, default=0)),
            )
    if "all" in changes and "screen" in changes:
        lhs, rhs = changes["all"], changes["screen"]
        assert rhs.items() <= lhs.items()
        print(
            "missed ordinals",
            len(lhs) - len(rhs),
            "level recall",
            sum(c - b for _, b, c in rhs.values())
            / sum(c - b for _, b, c in lhs.values()),
        )


if __name__ == "__main__":
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("foundry", type=Path)
    p.add_argument("connect", type=Path)
    p.add_argument("directories", type=Path, nargs="+")
    main(p.parse_args())
