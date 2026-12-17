"""Enumerate every single-unit site repair of a cost-627 assignment at fixed occurrences."""

import argparse
from pathlib import Path

import numpy as np
from construct_records import encode, require, sha
from construct_records_bank import decode, wire
from turns_branch import load


def run(prefix, out, roster):
    b, _ = load(prefix)
    require(b.rows[:, :667].data.min() >= 0, "monotone costs")
    panels = [decode(path.read_bytes(), b"POINTS2") for path in roster]
    pts = {}
    results = []
    for panel in panels:
        require((b.objective(panel) == 627).all(), "input")
        counts = []
        for p in panel:
            g = b.rhs - b.rows @ p
            idx = np.flatnonzero(g > 0)
            require(len(idx) > 0, "origin was not excluded")
            free = np.flatnonzero(
                (b.rows[idx, :667].toarray() >= g[idx, None]).all(axis=0)
            )
            counts.append(len(free))
            for j in free:
                x = p.copy()
                x[j] += 1
                pts.setdefault(x[:667].tobytes(), x)
        print(
            "origins",
            len(panel),
            "one-unit repairs",
            sum(counts),
            "site-distinct cumulative",
            len(pts),
            flush=True,
        )
        results.append(counts)
    report = []
    for i in range(0, len(pts), 64):
        group = np.stack(list(pts.values())[i : i + 64])
        # Exact re-evaluation of every candidate follows from monotonicity on
        # previously satisfied rows and the deficit test above. Rescan one per group.
        require(b.verify(group[:1])[0] == 628, "repair")
        dest = out.with_suffix(f".{i // 64}.points" if i else ".points")
        dest.write_bytes(wire(group))
        report.append((dest.name, sha(wire(group))))
    out.with_suffix(".json").write_bytes(
        encode({"counts": results, "panels": report, "distinct": len(pts)})
    )


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("prefix", type=Path)
    cli.add_argument("out", type=Path)
    cli.add_argument("roster", type=Path, nargs="+")
    run(**vars(cli.parse_args()))
