"""Reconcile d10 panels against all additions and select native replay witnesses."""

import argparse
from pathlib import Path

import numpy as np
from construct_records import encode, require, sha
from stitches_branch import output, panel, read
from turns_branch import load


def greedy(hits):
    live = hits.any(axis=0)
    selected = []
    while live.any():
        i = int(hits[:, live].sum(axis=1).argmax())
        require(hits[i, live].any(), "uncovered")
        selected.append(i)
        live &= ~hits[i]
    return selected


def run(a):
    n = a.root
    families = {
        "old": [a.previous / "last.points"],
        "transfer": sorted(n.glob("base*.points")),
        "box": sorted(n.glob("extent*.points")),
        "distant": [n / "distant.point"],
        "nearest631": [n / "nearest.point"],
        "fixed631": [n / "fixed.point"],
        "one": [n / "one.points"],
        "local": [n / "around.points"],
    }
    allpts = panel([p for paths in families.values() for p in paths])
    lookup = {x[:667].tobytes(): i for i, x in enumerate(allpts)}
    ids = {
        label: [lookup[x[:667].tobytes()] for x in panel(paths)]
        for label, paths in families.items()
    }
    tags = a.stages
    b, _ = load(n / tags[-1])
    first = read(a.previous / "cross.info")["rows"]
    hits = b.rows[first:] @ allpts.T < b.rhs[first:, None]
    count = first
    changes = []
    for tag in tags:
        info = read(n / (tag + ".info"))
        require(count == info["parent"], "bad order")
        count = info["rows"]
        live = ~hits[: count - first].any(axis=0)
        row = {key: int(live[index].sum()) for key, index in ids.items()}
        changes.append(
            {
                "stage": tag,
                "rows": count,
                "objective": info["objective"],
                "survive": row,
                "total": int(live.sum()),
            }
        )
        print(changes[-1], flush=True)
    require(count == len(b.rhs), "row mismatch")
    selected = greedy(hits)
    report = {
        "prior": first,
        "all": len(allpts),
        "families": ids,
        "selected": [first + i for i in selected],
        "changes": changes,
        "panel_sha": {
            str(p): sha(p.read_bytes()) for paths in families.values() for p in paths
        },
        "hits": {str(first + i): np.flatnonzero(hits[i]).tolist() for i in selected},
    }
    print("chosen", report["selected"], flush=True)
    a.out.with_suffix(".json").write_bytes(encode(report))
    output(a.out, allpts)
    if live.any():
        output(a.out.with_name(a.out.name + "-pending"), allpts[live])


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    for k in ("previous", "root", "out"):
        cli.add_argument(k, type=Path)
    cli.add_argument("stages", nargs="+")
    run(cli.parse_args())
