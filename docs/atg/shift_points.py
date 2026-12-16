"""Reconstruct retained projections and exact integer panels for native import."""

import argparse
import json
from pathlib import Path

import construct_points as c
import construct_points_check as checker
import construct_records_bank as banks
import construct_records_pack as records
import numpy as np
from flow_records import read, require, sha

HISTORY = c.ROOT / "atg-construct.Ds7nvgQZ"
PINS = {
    "d1": "1f20794898988598417e9e4401453e516efa656eab476067eb6eed7269cdcec1",
    "d3": "282aee4a3cab0795de51c1c447b8919780fe18471ba87cdfebc873502c5fab20",
    "d4": "ffb4bd0b9040c22416b90be93dce7f5dbf28004b865c32ed385165154b04004a",
}


def source(name):
    path = HISTORY / "records" / name / "first/bank.txt"
    read(path, PINS[name])
    return path


def pool(name):
    known = set(records.names(source(name))[0])
    selected = {}

    def add(k, j):
        if k == "q":
            key = checker.unkey(k, j)
            if key not in known:
                selected[key] = None
        elif k == "g":
            for u, t, _ in j[1]:
                add(u, t)

    for folder in ("cliques", "continued", "tableau-d4"):
        for file in sorted((c.PRIOR / folder / name).glob("round-*.json")):
            for k, j, _, __ in json.loads(file.read_bytes())["terms"]:
                add(k, j)
    obs, ref = checker.observations(name)
    cache = {}
    return {k: checker.price(k, obs, ref, cache) for k in selected}


def wire(rows, sites):
    lines = [f"PROJECTIONS1 {sites} {len(rows)}"]
    for (_, (ranks, factors)), (a, b) in rows.items():
        require(dict(factors) == a and b > 0, "projection terms")
        lines.append(
            " ".join(
                map(
                    str,
                    [
                        "Q",
                        len(ranks),
                        len(factors),
                        b,
                        *ranks,
                        *(v for pair in factors for v in pair),
                    ],
                )
            )
        )
    return ("\n".join(lines) + "\n").encode()


def evaluate(rows, panel):
    return np.array(
        [sum(w * panel[:, i - 1] for i, w in a.items()) - b for a, b in rows.values()]
    )


def five():
    path = HISTORY / "points/sparse/d1/rows.json"
    return [checker.unkey(k, j) for k, j in json.loads(path.read_bytes())]


def build(name, folder, check):
    bank = banks.load(source(name))
    old = (HISTORY / "records" / name / "second/points.txt").read_bytes()
    panel = banks.decode(old, b"POINTS2")
    objectives = bank.verify(panel)
    rows = pool(name)
    files = {
        "pool.txt": wire(rows, bank.sites),
        "old.txt": old,
        "old-sites.txt": banks.wire(panel[:, : bank.sites]).replace(
            b"POINTS2", b"POINTS1", 1
        ),
    }
    if name == "d1":
        require(len(rows) == 73 and np.all(objectives == 11006), "old panel")
        subset = {k: rows[k] for k in five()}
        files["five.txt"] = wire(subset, bank.sites)
        drops = np.concatenate(
            [
                banks.decode(
                    (HISTORY / f"points/sparse/d1/drop-{j}.txt").read_bytes(),
                    b"POINTS2",
                )
                for j in range(len(subset))
            ]
        )
        require(np.all(bank.verify(drops) == 11006), "deletion cost")
        require(
            np.array_equal(evaluate(subset, drops) < 0, np.eye(5, dtype=bool)),
            "deletion pattern",
        )
        files["drops.txt"] = banks.wire(drops)
    out = folder / name
    if not check:
        out.mkdir(parents=True, exist_ok=True)
    for file, raw in files.items():
        if check:
            read(out / file, sha(raw))
        else:
            (out / file).write_bytes(raw)
    print(
        name,
        len(rows),
        int(objectives.min()),
        int(objectives.max()),
        sha(files["pool.txt"]),
        flush=True,
    )


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("out", type=Path)
    parser.add_argument("--cases", nargs="+", choices=PINS, default=tuple(PINS))
    parser.add_argument("--check", action="store_true")
    args = parser.parse_args()
    for name in args.cases:
        build(name, args.out, args.check)


if __name__ == "__main__":
    main()
