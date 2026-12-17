"""Preserve charged labels while carrying exact finite domain support forward."""

import argparse
from pathlib import Path

import numpy as np
from construct_records import encode, require, sha
from futures_branch_roster import read_layer
from preserve_branch import bi
from stitches_branch import panel, read
from stitches_branch_summary import greedy
from turns_branch import load


def run(a):
    b, _ = load(a.prefix)
    roster = a.prefix.parent
    panels = {name: read_layer(roster, name) for name in ("d2", "d3", "d4")}
    panels["hot"] = panel([roster / "hot.point"])
    x = np.vstack(list(panels.values()))
    first = 1211872
    require(
        b.rows[first:, 667:].nnz == 0 and b.rows[first:].sum(axis=1).max() < 10**6,
        "site claims",
    )
    hits = b.rows[first:] @ x.T < b.rhs[first:, None]
    basis = bi.terms(read(a.tree))
    cover = set(read(a.old / "total.json")["selected"]) | {
        i + first for i in greedy(hits)
    }
    selected = set(basis) | cover
    for extra in a.extra:
        selected.update(read(extra)["selected"])
    out = {
        "selected": sorted(selected),
        "cover": sorted(cover),
        "basis": sha(a.tree.read_bytes()),
        "sources": {str(p): sha(p.read_bytes()) for p in a.extra},
        "bank": a.prefix.name,
    }
    require(min(selected) >= 0 and max(selected) < len(b.rhs), "bank scope")
    k = 0
    for name, p in panels.items():
        out[name] = np.flatnonzero(~hits[:, k : k + len(p)].any(axis=0)).tolist()
        k += len(p)
    a.out.write_bytes(encode(out))
    print(
        "basis",
        len(basis),
        "selected",
        len(selected),
        "cover",
        len(cover),
        "alive",
        {key: len(out[key]) for key in panels},
        flush=True,
    )


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    for key in ("old", "prefix", "tree", "out"):
        cli.add_argument(key, type=Path)
    cli.add_argument("extra", type=Path, nargs="+")
    run(cli.parse_args())
