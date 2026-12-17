"""Reproduce the d7 focal scans and transfer pair and triple pricing to d10."""

import argparse
from pathlib import Path

import construct_records_bank as banks
import reach_records as rr
from construct_records import encode, require, sha
from foundry_growth import POINT, prior, read
from foundry_growth_pair import search
from frontier_actions import table

POINTS = (
    "cross-0-622",
    "cross-622",
    "join-623",
    "merge-622",
    "native-623",
    "rescue-0-623",
    "rescue-11-622",
    "rescue-8-622",
)


def transfer(root, check):
    work = root / "cross"
    exe = work / "pair"
    rows = []

    def probe(name, source, point, expected=None):
        codes = rr.columns(*rr.data(source))
        x = banks.decode(point, b"POINTS2")[0]
        row = {
            "name": name,
            "source": sha(source.read_bytes()),
            "point": sha(point),
            "sites": len(codes),
            "tips": len(codes[0]),
        }
        require(len(x) >= len(codes), "missing site prices")
        row["score"] = sum(max(c) for c in codes) + sum(map(int, x[: len(codes)]))
        for mode in ("pairs", "triples"):
            offers, tested, count = search(exe, codes, x, mode == "triples")
            row[mode] = tested
            row[mode + "_hits"] = count
            row[mode + "_usable"] = len(offers)
            if expected is not None:
                require(encode(offers) == expected.read_bytes(), "changed d7 support")
                break
        rows.append(row)
        print(name, list(row.values())[5:], flush=True)

    d7 = root / "growth"
    old = prior(d7)
    for folder in ("", "pool/alias", "joint"):
        p = (
            (d7 / folder / "integer-cover.txt").read_bytes()
            if folder
            else read(old / "joint.txt", POINT)
        )
        probe(
            folder or "original", old / "wider/source.pb", p, d7 / folder / "pairs.json"
        )
    d10 = root / "parity"
    for name in POINTS:
        probe(name, d10 / "grow-622/source.pb", (d10 / (name + ".point")).read_bytes())
        require(rows[-1]["score"] == int(name.split("-")[-1]), "changed total")
    result = work / "transfer.tsv"
    cols = list(rows[-1])
    table(
        result,
        [{k: r.get(k, "") for k in cols} for r in rows],
        check=check or result.exists(),
    )


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("archive", type=Path)
    cli.add_argument("--check", action="store_true")
    args = cli.parse_args()
    transfer(args.archive.resolve(), args.check)
