"""Finite conditional reattachment scan. Full repricing validates every selected endpoint."""

import argparse
import subprocess
from pathlib import Path
from time import monotonic

from cursors_signal import Forest, require
from cursors_signal_grid import proposals
from cursors_signal_native import encode
from frontier_actions import digest, table

HEADER = (
    "idx",
    "step",
    "initial",
    "start",
    "best",
    "direct",
    "queries",
    "selected",
    "strict",
    "recovered",
    "ties",
    "different",
    "cut",
    "edge",
)


def colours(g, state):
    return "".join(
        str(next(i for i, mask in enumerate(state) if mask >> j & 1))
        for j in range(len(g.active))
    )


def serial(g, t):
    records = []

    def visit(u):
        if u < g.n:
            return u
        left, right = g.children[u]
        pair = visit(left), visit(right)
        records.append(pair)
        return len(records) + g.n - 1

    require(visit(t) == 2 * g.n - 2, "wrong tree size")
    return " ".join(str(i) for pair in records for i in pair)


def serialize(g, trees, rounds, seed):
    data = [f"{g.n} {len(g.active)} {len(trees)} {rounds} {seed}", colours(g, g.ref)]
    data.extend(colours(g, p) for p in g.profiles[: g.n])
    data.extend(serial(g, t) for t in trees)
    return "\n".join(data) + "\n"


def read_scan(g, trees, text):
    rows = []
    final = []
    price = [g.score(t) for t in trees]
    for line in text.splitlines():
        if line.startswith("tree "):
            i, value, *joins = map(int, line.split()[1:])
            idx = list(range(g.n))
            for a, b in zip(joins[::2], joins[1::2], strict=True):
                idx.append(g.combine(idx[a], idx[b]))
            t = idx[-1]
            require(
                i == len(final)
                and len(idx) == 2 * g.n - 1
                and g.tax[t] == (1 << g.n) - 1
                and value == price[i] == g.score(t),
                "endpoint",
            )
            final.append(t)
        else:
            r = dict(zip(HEADER, map(int, line.split()), strict=True))
            i = r["idx"]
            require(
                price[i] == r["start"] and r["best"] <= r["direct"] <= r["start"],
                "price order",
            )
            price[i] = r["best"]
            rows.append(r)
    require(len(final) == len(trees), "missing result")
    return rows, final


def scan(exe, g, trees, rounds, seed, path, check):
    payload = serialize(g, trees, rounds, seed)
    t0 = monotonic()
    raw = subprocess.run(
        [exe], input=payload, text=True, capture_output=True, check=True
    )
    elapsed = monotonic() - t0
    if check or path.exists():
        require(path.read_text() == raw.stdout, "changed attachment scan")
    else:
        path.write_text(raw.stdout)
    rows, final = read_scan(g, trees, raw.stdout)
    return rows, final, elapsed


def materialize(root, check):
    origin = root.parent / "atg-ab.AcpRA1PF/proofs/d10/lower/source.pb"
    path = root / "signal/incumbent/run"
    require(digest(path / "source.pb") == digest(origin), "historical owner")
    return path / "grammar-000000"


def run(root, group, check):
    folder = root / "signal"
    target = folder / "spr"
    target.mkdir(exist_ok=True)
    if group == "near":
        path = materialize(root, check)
        g = Forest(path)
        trees = [
            t for _, _, t in proposals(g, "distinct-near", False) if g.score(t) == 629
        ]
        rounds = 4
    else:
        path = folder / "paid/d10" / group / "run/search-000003"
        g = Forest(path)
        trees = [g.witness]
        rounds = 16
    rows, final, elapsed = scan(
        folder / "spr-scan", g, trees, rounds, 788039, target / (group + ".log"), check
    )
    best = min(final, key=g.score)
    summary = target / (group + ".tsv")
    table(summary, rows, check=check or summary.exists())
    endpoint = target / (group + ".pb")
    price, ua = encode(g, best, endpoint, check)
    print(group, len(trees), len(rows), g.start, price, ua, elapsed, flush=True)


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("archive", type=Path)
    cli.add_argument("group", choices=["prefix", "direct", "size", "near"])
    cli.add_argument("--check", action="store_true")
    args = cli.parse_args()
    run(args.archive.resolve(), args.group, args.check)
