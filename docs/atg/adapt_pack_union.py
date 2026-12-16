"""Repack the union of saved supports with independent pricing batches."""

import argparse
import json
from fractions import Fraction
from math import ceil
from pathlib import Path

import adapt_pack as pack
from adapt_separate_replay import collect
from flow_records import require
from response_records import encode


def add_support(x, rows, obj):
    """Decode a packed receipt. Any new q row is a four-rank unit pair witness."""

    def decode(kind, j):
        if kind == "q":
            key = kind, (tuple(j[0]), tuple(map(tuple, j[1])))
            if key not in rows:
                require(
                    len(j[0]) == 4 and len(j[1]) == 2 and all(v == 1 for _, v in j[1]),
                    "unknown q width",
                )
                rows[key] = dict(j[1]), 1
        elif kind == "g":
            div, items = j
            terms = tuple((decode(k, i), m) for k, i, m in items)
            key = kind, (div, terms)
            rows[key] = pack.hr.cg(rows, div, terms)
        elif kind == "m":
            groups, h = j
            key = (
                kind,
                tuple(sorted((b, x.cols[b][0][r]) for b, tips in groups for r in tips)),
            )
            require(key in rows and rows[key][1] == h, "unknown localized debit")
        else:
            key = kind, j
            require(key in rows, "unknown primitive")
        return key

    selected = {decode(k, j): Fraction(n, d) for k, j, n, d in obj["terms"]}
    pack.proposal(x, rows, selected, Fraction(obj["total"]))


def run(args, name):
    folder = args.out / name
    folder.mkdir()
    x, rows, _ = pack.bank.load(name, folder)
    if args.steps >= 0:
        rows.update(collect(args.root / "separate", name, args.steps))
    pack.bank.add(
        rows, json.loads((args.root / "face" / name / "shapes.json").read_text())
    )
    expected = (
        None
        if args.sources is None
        else json.loads((args.sources / name / "sources.json").read_bytes())
    )
    sources = {}
    for d in ("t1", "long-" + name):
        for p in sorted((args.root / "pack" / d / name).glob("round-*.json")):
            source = str(p.relative_to(args.root))
            if expected is not None and source not in expected:
                continue
            obj = json.loads(p.read_bytes())
            add_support(x, rows, obj)
            sources[source] = obj["total"]
    require(
        sources and (expected is None or sources == expected),
        "input support manifest mismatch",
    )
    (folder / "sources.json").write_bytes(encode(sources))
    print(name, len(sources), len(rows), flush=True)
    prices = {}
    for it in range(args.rounds + 1):
        if it:
            pack.flow_bank.cuts(rows, prices, 41 + it)
        z, m, prices = pack.hs.propose(x, rows)
        obj = pack.proposal(x, rows, m, z)
        print(name, it, str(z), float(z), ceil(z), flush=True)
        (folder / f"round-{it}.json").write_bytes(encode(obj))
    pack.publish(args, name, obj, ceil(z))


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("root", type=Path)
    cli.add_argument("out", type=Path)
    cli.add_argument("--cases", nargs="+", default=["d1", "d3", "d4"])
    cli.add_argument(
        "--sources",
        type=Path,
        help="Reuse an archived union directory and its per-case support manifests",
    )
    cli.add_argument("--steps", type=int, default=2)
    cli.add_argument("--rounds", type=int, default=1)
    cli.add_argument(
        "--binary", type=Path, default=pack.bank.PREVIOUS / "build2/larch3"
    )
    args = cli.parse_args()
    args.out.mkdir(parents=True)
    (args.out / "logs").mkdir()
    for case in args.cases:
        run(args, case)
