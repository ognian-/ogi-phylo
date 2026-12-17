"""Append and price independently generated repair rows on a fixed d10 bank."""

import argparse
import functools
import json
import operator
from pathlib import Path

import numpy as np
from construct_records import encode, require, sha
from cursors_dual_search import expand
from repairs_branch import claim as old_claim
from repairs_branch import parse, read, solve
from stitches_branch import output, panel
from turns_branch import load


def weighted(row):
    """Return kind, independently checked operands, index and detached sites."""
    if len(row) == 5 and row[-1] == "h":
        sites, debit, subset, w, _ = row
        old_claim([[sites], [debit], 0])
        require(
            type(w) is int
            and 1 <= w < 1000
            and subset == sorted(subset)
            and subset
            and max(subset.count(i) for i in subset) <= 2
            and set(subset) <= set(sites),
            "subset",
        )
        return "h", [sites], [debit], w, subset
    if len(row) == 4 and row[-1] == "f":
        old_claim(row[:3])
        sets, costs, r = row[:3]
        require(len(sets) == 3 and r >= 2, "split")
        return "f", sets, costs, r, []
    old_claim(row)
    sets, costs, r = parse(row)
    return (
        (
            "u"
            if len(row) == 4
            else "r"
            if len(sets) == 2
            else "t"
            if len(sets) == 3
            else "w"
        ),
        sets,
        costs,
        r,
        [],
    )


def claim(row):
    kind, sets, costs, r, sub = weighted(row)
    if kind == "h":
        return sorted(sets[0] * r + sub), r * (costs[0] + 1)
    if kind == "f" and r >= 3:
        return sorted(sets[0] * 3 + sets[1] * 2 + sets[2] * 2), 3 * costs[0] + 2 * sum(
            costs[1:]
        ) + 2 * r
    return sorted(functools.reduce(operator.iadd, sets, [])), sum(costs) + r


def menus(paths):
    for path in paths:
        rows = read(path)
        if path.suffix == ".single":
            rows = [[[s], [d], 0] for s, d in rows]
        if path.suffix in (".cuts", ".cover"):
            rows = [[*r, "h"] for r in rows]
        yield path, rows


def run(a):
    parent, d = load(a.prefix)
    n = len(parent.rhs)
    out = a.out
    require(not out.with_suffix(".info").exists(), "output occupied")
    prior = read(a.prefix.with_suffix(".info"))["prior"]
    previous = read(a.prefix.with_suffix(".extra"))
    require(n == len(previous) + prior and n >= 1210600, "base")
    add = []
    seen = set()
    meta = []
    for path, rows in menus(a.menus):
        first = len(add)
        for row in rows:
            cols, debit = claim(row)
            k = tuple(cols), debit
            if k not in seen:
                seen.add(k)
                add.append(row)
        meta.append(
            {
                "source": str(path),
                "sha256": sha(path.read_bytes()),
                "read": len(rows),
                "start": n + first,
                "end": n + len(add),
            }
        )
    print("appending", len(add), flush=True)
    b = expand(parent, [claim(row) for row in add])
    for m in meta:
        gap = b.rhs[m["start"] : m["end"]] - b.rows[m["start"] : m["end"]] @ d["x"]
        m["LP_hits"] = int((gap > 1e-6).sum())
        m["max_gap"] = float(gap.max(initial=0))
    out.with_suffix(".extra").write_text(json.dumps(previous + add))
    v, active = solve(b, d, out)
    for m in meta:
        m["paid"] = int(np.sum((active >= m["start"]) & (active < m["end"])))
    info = {
        "rows": len(b.rhs),
        "prior": prior,
        "parent": n,
        "new": len(add),
        "menus": meta,
        "objective": v,
        "paid": len(active),
        "new_paid": int(np.sum(active >= n)),
    }
    print(info, flush=True)
    out.with_suffix(".info").write_bytes(encode(info))


def grade(a):
    # The input panel's parent is checked once at creation. Regrade only
    # appended rows against these exact integer assignments.
    t = read(a.prefix.with_suffix(".info"))
    n = a.start
    require(t["prior"] <= n <= t["rows"], "starting ordinal")
    x = panel(a.menus)
    from scipy import sparse

    b = sparse.load_npz(a.prefix.with_suffix(".csr.npz"))[n:]
    rhs = np.load(a.prefix.with_suffix(".npz"))["B"][n:]
    hits = np.concatenate(
        [
            np.count_nonzero(b @ x[i : i + 48].T < rhs[:, None], axis=0)
            for i in range(0, len(x), 48)
        ]
    )
    live = x[hits == 0]
    print(a.out, len(x), "survive", len(live), flush=True)
    if len(live):
        output(a.out, live)
    a.out.with_suffix(".grade").write_bytes(encode(hits.tolist()))


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("prefix", type=Path)
    cli.add_argument("out", type=Path)
    cli.add_argument("menus", nargs="+", type=Path)
    cli.add_argument("--start", type=int)
    args = cli.parse_args()
    (grade if args.start is not None else run)(args)
