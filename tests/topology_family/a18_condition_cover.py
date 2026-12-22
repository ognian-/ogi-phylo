"""Reclassify A18 witnesses after the independent d10 transfer run."""
from argparse import ArgumentParser
from collections import defaultdict
from pathlib import Path

from a15_founder import check, parse, table
from a15_temporal import rows
from a18_condition_seed import address, digest, restrictions


def run(receipt, out):
    check(digest(receipt) == "1c01aeb3d0fbf77601b00be729e1c88e59f8dbddde365bef195b18978a8f38c8",
          "changed A18 cover")
    targets = defaultdict(dict)
    for r in rows(receipt):
        box, piece = address(r)
        targets[box][piece] = restrictions(r)
    origins = {int(r["case"]): r for r in rows(out/"cases.tsv")}
    result = []
    for path in ("trajectory-trees", "hull-trees", "union-trees"):
        for r in rows(out/(path+".tsv")):
            i = int(r.get("case", 1))
            box, piece = address(origins[i])
            rights = parse(r["clades"])
            hits = [k for k, (a, b) in targets[box].items() if a <= rights and not rights & b]
            check(len(hits) <= 1, "overlap")
            result.append((i, box, piece, r.get("arm", path.split("-")[0]),
                           r.get("step", r.get("ceiling", "-")), r["score"], hits[0] if hits else "-"))
    table(out/"d10-conditioned-cover.tsv", "case box piece arm index score a18_piece", result)


if __name__ == "__main__":
    cli = ArgumentParser(description=__doc__)
    cli.add_argument("receipt", type=Path)
    cli.add_argument("out", type=Path)
    args = cli.parse_args()
    run(args.receipt, args.out)
