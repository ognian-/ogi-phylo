"""Cross-check raw fan scans, and explore directed subtree exchanges."""

import argparse
import gc
from pathlib import Path
from subprocess import run
from time import monotonic

from construct_panel_donors import call
from cursors_signal import native, parse_tree, require
from cursors_signal_attach import serialize
from cursors_signal_native import encode
from frontier_actions import digest, table
from repairs_signal import CASES, SPECIAL, SPECS, D, forest, host, location

KEYS = [
    "index",
    "step",
    "start",
    "best",
    "tested",
    "strict",
    "equal",
    "x",
    "a",
    "y",
    "b",
]


def parse(g, text):
    rows = []
    final = []
    for line in text.splitlines():
        k, *vals = line.split()
        ids = list(map(int, vals))
        if k == "tree":
            i, p, *joins = ids
            nodes = list(range(g.n))
            for a, b in zip(joins[::2], joins[1::2], strict=True):
                nodes.append(g.combine(nodes[a], nodes[b]))
            t = nodes[-1]
            require(
                len(nodes) == 2 * g.n - 1
                and g.tax[t] == (1 << g.n) - 1
                and p == g.score(t)
                and p == rows[-1]["best"]
                and i == len(final),
                "tree",
            )
            final.append(t)
        else:
            require(k == "pass", "format")
            r = dict(zip(KEYS, ids, strict=True))
            if r["step"]:
                require(r["start"] == rows[-1]["best"], "scan")
            require((r["strict"] > 0) == (r["best"] < r["start"]), "move")
            rows.append(r)
    return rows, final


def scan(root, case, check):
    g = forest(root, case, check)
    folder = root / "signal/cross" / case
    folder.mkdir(parents=True, exist_ok=True)
    t0 = monotonic()
    report = run(
        [root / "signal/swap"],
        input=serialize(g, [g.witness], 3, 788039),
        text=True,
        capture_output=True,
        check=True,
    )
    elapsed = monotonic() - t0
    log = folder / "walk.log"
    if log.exists() or check:
        require(log.read_text() == report.stdout, "trace")
    else:
        log.write_text(report.stdout)
    rows, final = parse(g, report.stdout)
    t = final[0]
    price = g.score(t)
    require(rows[0]["start"] == g.start, "wrong start")
    print(
        case,
        g.start,
        price,
        sum(r["strict"] for r in rows),
        rows[0]["equal"],
        round(elapsed, 4),
        flush=True,
    )
    if price < g.start:
        path = folder / "winner.pb"
        cost, ua = encode(g, t, path, check)
        require(cost == price, "wrong price")
        cmd = [
            root.parent / D / "release/install/bin/larch3",
            "joint",
            "--alternative-nni",
            g.path / "source.pb",
            path,
            folder / "next.pb",
            "incumbent",
            0,
            4,
            128,
            788039,
            500000000,
            536870912,
            120000,
        ]
        call(folder, cmd, 15, "price", (0,), check)
        quote = dict(
            k.split("=", 1) for k in (folder / "price.stdout").read_text().split()[1:]
        )
        require(int(quote["literal"]) == int(quote["start"]) == price, "quote")
        if price < int(SPECS[host(case)]["upper"]):
            print("RECORD", case, path, digest(path), quote["best"], ua, flush=True)
    del g
    gc.collect()
    return [dict(case=case, **r) for r in rows]


def raw(root, check):
    source = location(root, "old")
    expected = native(source)
    obs, _, _, _, _ = parse_tree(expected, literal=True)
    scores = []
    for k in [32, 0]:
        path = root / "signal/raw" / str(k)
        outfile = path / "donor.pb"
        cmd = [
            root / "release/fan/bin/larch3",
            "joint",
            "--tbr-donor",
            source,
            outfile,
            k,
            3000000000,
            536870912,
            180000,
        ]
        charge = call(path, cmd, 15, "price", (0,), check)
        q = dict(
            k.split("=", 1) for k in (path / "price.stdout").read_text().split()[1:]
        )
        result = native(outfile)
        got, _, _, p, ua = parse_tree(result, literal=True)
        require(
            q["status"] == "complete"
            and int(q["best"]) == p
            and got == obs
            and result.reference == expected.reference,
            "raw trace",
        )
        print(
            "raw",
            k,
            q["literal"],
            q["start"],
            q["best"],
            q["refinements"],
            ua,
            q["work"],
            flush=True,
        )
        scores.append(dict(k=k, **q, ua=ua, sha=digest(outfile), cpu_s=charge["cpu_s"]))
    return scores


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("archive", type=Path)
    cli.add_argument("action", choices=("cross", "raw"))
    cli.add_argument("--check", action="store_true")
    args = cli.parse_args()
    root = args.archive.resolve()
    cases = [
        "d10",
        "d1",
        "d3",
        "d4",
        *[c for c in CASES if c not in ("d1", "d3", "d4", "d10")],
        *SPECIAL,
    ]
    result = (
        raw(root, args.check)
        if args.action == "raw"
        else [r for c in cases for r in scan(root, c, args.check)]
    )
    dest = root / "signal" / (args.action + ".tsv")
    table(dest, result, check=args.check or dest.exists())
