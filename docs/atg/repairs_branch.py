"""Append new occurrence claims to the d10 relaxation and score its fixed panel."""

import argparse
import json
from pathlib import Path
from time import monotonic

import active_parity as ap
import numpy as np
from construct_records import encode, require, sha
from construct_records_bank import decode, wire
from cursors_dual_search import expand
from scipy import sparse
from turns_branch import load


def read(path):
    return json.loads(path.read_bytes())


def roster(root):
    data = read(root / "next.json")
    arrays = []
    for name, digest in data["panels"]:
        raw = (root / name).read_bytes()
        require(sha(raw) == digest, "frozen panel digest")
        arrays.append(decode(raw, b"POINTS2"))
    points = np.vstack(arrays)
    require(
        len(points) == data["distinct"] == 1226
        and np.all(points[:, :667].sum(axis=1) == 253),
        "panel",
    )
    return points


def write_panel(out, points):
    for i in range(0, len(points), 64):
        f = out.with_suffix(f".{i // 64}.points" if i else ".points")
        f.write_bytes(wire(points[i : i + 64]))


def verify(root, out):
    b, _d = load(root / "pass6")
    X = roster(root)
    for k in range(0, len(X), 12):
        require((b.verify(X[k : k + 12]) == 628).all(), "incorrect costs")
        if k % 120 == 0:
            print("verified", k, flush=True)
    (out / "basis.json").write_bytes(
        encode(
            {
                "rows": len(b.rhs),
                "bank": sha((root / "pass6.csr.npz").read_bytes()),
                "points": len(X),
            }
        )
    )


def parse(row):
    if len(row) == 7:
        _i, _j, r, p, q, u, v = row
        return [u, v], [p, q], r
    if len(row) == 4 and row[-1] == "u":
        return row[:3]
    require(len(row) == 3, "claim arity")
    return row


def key(row):
    sets, debits, bonus = parse(row)
    if len(row) == 4:
        return (
            "u",
            tuple(sets[0]),
            debits[0],
            tuple(
                sorted((tuple(s), v) for s, v in zip(sets[1:], debits[1:], strict=True))
            ),
            bonus,
        )
    return tuple(
        sorted((tuple(s), v) for s, v in zip(sets, debits, strict=True))
    ), bonus


def claim(row):
    sets, costs, bonus = parse(row)
    require(
        1 <= len(sets) == len(costs) <= 4
        and len({tuple(s) for s in sets}) == len(sets),
        "operands",
    )
    require(
        all(
            s == sorted(set(s)) and 1 <= len(s) <= 32 and 0 <= min(s) <= max(s) < 667
            for s in sets
        ),
        "support",
    )
    require(
        all(type(v) is int and 0 < v < 10000 for v in costs)
        and type(bonus) is int
        and 0 <= bonus < 1000,
        "debit",
    )
    return sorted(t for s in sets for t in s), sum(costs) + bonus


def score(b, old, x):
    A = b.rows[old:, :667]
    require(b.rows[old:, 667:].nnz == 0 and A.data.min(initial=0) >= 0, "index")
    return np.concatenate(
        [
            np.count_nonzero(A @ x[i : i + 32, :667].T < b.rhs[old:, None], axis=0)
            for i in range(0, len(x), 32)
        ]
    )


def solve(b, d, tag):
    active = d["active"][d["y"] > 1e-10]
    miss = b.rhs - b.rows @ d["x"]
    ids = np.flatnonzero(miss > 1e-6)
    if len(ids):
        active = np.unique(
            np.r_[active, ids[np.argsort(-miss[ids], kind="stable")[:384]]]
        )
        v, x, y, act = ap.restore(b, b.rows, b.rhs, active, trace=True)
    else:
        x, y, act = d["x"], d["y"], d["active"]
        v = 375 + x[:667].sum()
    require(
        np.max(b.rhs - b.rows @ x) < 1.001e-6
        and np.min(y) > -1e-6
        and np.min(x) > -1e-6
        and abs(v - 375 - b.rhs[act] @ y) < 1e-5,
        "full optimum",
    )
    dual = b.rows[act].T @ y
    require(np.max(dual - (np.arange(b.columns) < 667)) < 1e-6, "budget")
    sparse.save_npz(tag.with_suffix(".csr.npz"), b.rows, compressed=False)
    np.savez(tag.with_suffix(".npz"), B=b.rhs, active=act, y=y, x=x)
    print("full LP", v, len(b.rhs), flush=True)
    return float(v), act[y > 1e-9]


def run(a):
    t = monotonic()
    out = a.out
    parent, d = load(a.prefix)
    n = len(parent.rhs)
    prior = read(a.prefix.with_suffix(".info"))["prior"]
    previous = read(a.prefix.with_suffix(".extra"))
    require(
        n == len(previous) + prior
        and n >= 1054484
        and not out.with_suffix(".info").exists(),
        "snapshot",
    )
    used = {key(z) for z in previous}
    add = []
    runs = []
    for path in a.menus + (a.core or []):
        menu = read(path)
        if a.core and path in a.core:
            menu = [[*r, "u"] for r in menu]
        start = len(add)
        for row in menu:
            k = key(row)
            if k not in used:
                used.add(k)
                add.append(row)
        runs.append((path.name, len(menu), len(add) - start))
    print("menus", runs, flush=True)
    b = expand(parent, [claim(row) for row in add])
    p = roster(a.frozen)
    inherited = (
        np.asarray(read(a.prefix.with_suffix(".hits")), dtype=np.int64)
        if n > 1054484
        else np.zeros(len(p), dtype=np.int64)
    )
    require(inherited.shape == (len(p),), "frozen parent count")
    hits = inherited + score(b, n, p)
    actual = np.flatnonzero(hits == 0)
    print(
        "surviving",
        len(actual),
        "first-family",
        int((actual < 1038).sum()),
        "seconds",
        round(monotonic() - t, 2),
        flush=True,
    )
    if len(actual):
        write_panel(out, p[actual])
    out.with_suffix(".hits").write_bytes(encode(hits.tolist()))
    if a.panels:
        x = np.vstack([decode(f.read_bytes(), b"POINTS2") for f in a.panels])
        require((x[:, :667].sum(axis=1) == 253).all(), "supplement budget")
        z = score(b, 1054484, x)
        print("fresh passes appended rows", len(z), sum(z == 0), flush=True)
        out.with_suffix(".supplement").write_bytes(encode(z.tolist()))
    out.with_suffix(".extra").write_text(json.dumps(previous + add))
    v, active = solve(b, d, out)
    summary = {
        "rows": len(b.rhs),
        "prior": prior,
        "parent": n,
        "new": len(add),
        "menus": runs,
        "alive": len(actual),
        "family": int((actual < 1038).sum()),
        "objective": v,
        "paid": len(active),
        "new_paid": int(np.sum(active >= n)),
    }
    print(summary, flush=True)
    out.with_suffix(".info").write_bytes(encode(summary))


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("frozen", type=Path)
    cli.add_argument("prefix", type=Path)
    cli.add_argument("out", type=Path)
    cli.add_argument("menus", type=Path, nargs="+")
    cli.add_argument("--core", type=Path, nargs="+")
    cli.add_argument("--panels", type=Path, nargs="+")
    run(cli.parse_args())
