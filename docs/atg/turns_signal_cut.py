"""Finite two-sided tree bisection and reconnection, including the reference leaf."""

import argparse
from pathlib import Path
from subprocess import run
from time import monotonic

from construct_panel_donors import call
from cursors_signal import Forest, require
from cursors_signal_attach import serialize
from cursors_signal_native import encode
from frontier_actions import digest, table
from turns_signal import W

FIELDS = [
    "idx",
    "step",
    "initial",
    "best",
    "tests",
    "two_sided",
    "equal",
    "strict",
    "double_strict",
    "changed_neutral",
    "changed_sites",
    "both",
    "u",
    "v",
]


def parse(g, trees, log):
    rows = []
    final = []
    prices = [g.score(t) for t in trees]
    for line in log.splitlines():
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
                and value == prices[i] == g.score(t),
                "endpoint",
            )
            final.append(t)
        else:
            r = dict(zip(FIELDS, map(int, line.split()), strict=True))
            i = r["idx"]
            require(
                prices[i] == r["initial"]
                and r["best"] <= r["initial"]
                and (r["strict"] > 0) == (r["best"] < r["initial"]),
                "scan",
            )
            prices[i] = r["best"]
            rows.append(r)
    require(len(final) == len(trees), "missing result")
    return rows, final


def test_case(root, case, rounds, check, cpu, tabu=False):
    base = root / "signal" / ("walk" if tabu else "tbr-trials") / case
    pre = root / "release/cursor"
    w = root.parent / W
    if case.startswith("d") and case[1:].isdigit():
        start = w / "signal/late" / case / "run/grammar-000000"
    else:
        start = w / "signal/paid/d10" / case / "run/search-000003"
    g = Forest(start)
    before = g.score(g.witness)
    payload = serialize(g, [g.witness], rounds, 788039)
    binary = root / "signal" / "tbr-walk"
    base.mkdir(parents=True, exist_ok=True)
    t0 = monotonic()
    report = run(
        ["taskset", "-c", str(cpu), binary, *(["--tabu"] if tabu else [])],
        input=payload,
        text=True,
        capture_output=True,
        check=True,
    )
    elapsed = monotonic() - t0
    log = base / "walk.log"
    if check or log.exists():
        require(report.stdout == log.read_text(), "scan mismatch")
    else:
        log.write_text(report.stdout)
    rows, final = parse(g, [g.witness], report.stdout)
    price, ua = encode(g, final[0], base / "winner.pb", check)
    print(
        case,
        g.n,
        len(g.active),
        len(rows),
        before,
        price,
        sum(r["tests"] for r in rows),
        sum(r["strict"] for r in rows),
        elapsed,
        flush=True,
    )
    cmd = [
        pre / "bin/larch3",
        "joint",
        "--alternative-nni",
        start / "source.pb",
        base / "winner.pb",
        base / "next.pb",
        "incumbent",
        0,
        4,
        128,
        788039,
        500000000,
        536870912,
        120000,
    ]
    call(base, cmd, cpu, "price", (0,), check)
    quote = dict(
        k.split("=", 1) for k in (base / "price.stdout").read_text().split()[1:]
    )
    require(int(quote["literal"]) == int(quote["start"]) == price, "quote")
    aggregate = [
        dict(
            case=case,
            tips=g.n,
            sites=len(g.active),
            opening=before,
            terminal=price,
            ua=ua,
            next_price=quote["best"],
            work=quote["work"],
            owner=digest(base / "winner.pb"),
            **r,
        )
        for r in rows
    ]
    path = base / "summary.tsv"
    table(path, aggregate, check=check or path.exists())


if __name__ == "__main__":
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("archive", type=Path)
    p.add_argument("cases")
    p.add_argument("rounds", type=int)
    p.add_argument("--check", action="store_true")
    p.add_argument("--cpu", type=int, default=14)
    p.add_argument("--tabu", action="store_true")
    args = p.parse_args()
    for c in args.cases.split(","):
        test_case(
            args.archive.resolve(),
            c,
            args.rounds,
            args.check,
            args.cpu,
            args.tabu,
        )
