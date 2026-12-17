"""Reconcile immutable E2/E3 assignments, their new misses and a row cover."""

import argparse
from pathlib import Path

import numpy as np
from construct_records import encode, require, sha
from construct_records_bank import decode
from stitches_branch import output, read
from stitches_branch_summary import greedy
from turns_branch import load


def read_layer(root, name):
    d = read(root / (name + ".json"))
    arrays = []
    for fname, digest in d["panels"]:
        raw = (root / fname).read_bytes()
        require(sha(raw) == digest, "changed panel")
        arrays.append(decode(raw, b"POINTS2"))
    X = np.vstack(arrays)
    require(
        len(X) == d["count"] == len(d["moves"])
        and (X[:, :667].sum(axis=1) == 253).all(),
        "verified roster",
    )
    return X


def run(a):
    parent = read(a.old / "end.info")
    original = read(a.old / "total.json")
    first = parent["rows"]
    prefix = a.root / a.stages[-1]
    b, _ = load(prefix)
    panels = {k: read_layer(a.root, k) for k in ("d2", "d3")}
    if a.extended:
        panels["d4"] = read_layer(a.root, "d4")
        panels["hot"] = decode((a.root / "hot.point").read_bytes(), b"POINTS2")
    whole = np.vstack(list(panels.values()))
    require(len(np.unique(whole[:, :667], axis=0)) == len(whole), "repeated assignment")
    cursor = 0
    bounds = {}
    for key, points in panels.items():
        bounds[key] = slice(cursor, cursor + len(points))
        cursor += len(points)
    hits = b.rows[first:] @ whole.T < b.rhs[first:, None]
    count = first
    changes = []
    for stage in a.stages:
        info = read(a.root / (stage + ".info"))
        require(count == info["parent"], "bad order")
        count = info["rows"]
        live = ~hits[: count - first].any(axis=0)
        row = dict(
            stage=stage,
            rows=count,
            objective=info["objective"],
            **{key: int(live[idx].sum()) for key, idx in bounds.items()},
        )
        changes.append(row)
        print(row, flush=True)
    require(count == len(b.rhs), "row mismatch")
    selected = greedy(hits)
    report = dict(
        prior=first,
        all=len(whole),
        selected=original["selected"] + [i + first for i in selected],
        changes=changes,
        hits={str(first + i): np.flatnonzero(hits[i]).tolist() for i in selected},
        **{key: np.flatnonzero(live[idx]).tolist() for key, idx in bounds.items()},
    )
    if a.extend:
        report["selected"] = sorted(
            set(report["selected"]) | set(read(a.extend)["selected"])
        )
    print("chosen", report["selected"], "d2", report["d2"], flush=True)
    a.out.with_suffix(".json").write_bytes(encode(report))
    if live.any():
        output(a.out, whole[live])


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    for k in ("old", "root", "out"):
        cli.add_argument(k, type=Path)
    cli.add_argument("stages", nargs="+")
    cli.add_argument("--extended", action="store_true")
    cli.add_argument("--extend", type=Path)
    run(cli.parse_args())
