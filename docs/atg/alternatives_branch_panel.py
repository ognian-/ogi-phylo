"""Diversify a replacement panel after exact full-bank grading."""

import argparse
import json
from pathlib import Path

import numpy as np
from construct_records import encode, require
from construct_records_bank import decode, wire


def diverse(x, limit):
    require(1 <= limit <= 64 and x.ndim == 2 and len(x) > 0, "panel dimensions")
    distance = np.full(len(x), 1 << 50, dtype=np.int64)
    picked = []
    while len(picked) < limit and np.max(distance):
        j = int(np.argmax(distance))
        picked.append(j)
        distance = np.minimum(distance, np.abs(x - x[j]).sum(axis=1))
    return picked, distance


def panel(g, limit, verify=None):
    """Select by site distance, optionally rebuilding the complete integer bank."""
    if verify is not None:
        from bundles_integer import problem

        bank = problem(g.parent, verify)[0]
    grade = json.loads(g.read_bytes())
    rows, origins = [], []
    summary = {}
    for name, q in sorted(grade.items()):
        require(name == Path(name).name, "nonlocal panel name")
        data = decode((g.parent / name).read_bytes(), b"POINTS2")
        require(
            data.shape[1] == 1441
            and len(data) == len(q["cost"]) == len(q["missed"])
            and np.array_equal(data[:, :667].sum(axis=1) + 375, q["cost"]),
            "panel dimensions and costs",
        )
        misses = np.array(q["missed"])
        if verify is not None:
            for i in range(0, len(data), 8):
                counts = np.count_nonzero(bank.evaluate(data[i : i + 8]) < 0, axis=0)
                require(np.array_equal(counts, misses[i : i + 8]), "panel changed")
        keep = np.flatnonzero(misses == 0)
        summary[name] = len(keep)
        rows.extend(data[keep])
        origins.extend([[name, int(i)] for i in keep])
    require(rows, "empty panel")
    x = np.stack(rows)
    ids, distance = diverse(x[:, :667], limit)
    out = {
        "surviving": len(x),
        "by_origin": summary,
        "chosen": [origins[i] for i in ids],
        "radius": int(np.max(distance)),
    }
    print(out["surviving"], len(ids), out["radius"], summary)
    g.with_suffix(".selection").write_bytes(encode(out))
    g.with_suffix(".points").write_bytes(wire(x[ids]))


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("grade", type=Path)
    cli.add_argument("--limit", type=int, default=64)
    cli.add_argument("--verify", type=Path, help="Regrade all inputs against this bank")
    a = cli.parse_args()
    panel(a.grade, a.limit, a.verify)
