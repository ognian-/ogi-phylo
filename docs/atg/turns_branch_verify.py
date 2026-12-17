"""Cross-check every cost-628 repair and the closing proof's active rows."""

import argparse
import json
from fractions import Fraction
from pathlib import Path

from construct_records import encode, require, sha
from construct_records_bank import decode
from turns_branch import load


def verify(root):
    b, _ = load(root / "pass6")
    report = json.loads((root / "next.json").read_bytes())
    seen = set()
    for path, digest in report["panels"]:
        raw = (root / path).read_bytes()
        require(sha(raw) == digest, "panel mismatch")
        points = decode(raw, b"POINTS2")
        for i in range(0, len(points), 12):
            q = points[i : i + 12]
            require((b.verify(q) == 628).all(), "invalid repair")
            seen.update(t[:667].tobytes() for t in q)
        print(path, len(points), len(seen), flush=True)
    require(len(seen) == report["distinct"] == 1226, "distinct points")
    issued = root / "issued"
    hist = json.loads((issued / "audit.json").read_bytes())
    proof = sha((issued / "proof.txt").read_bytes())
    require(
        hist["proof"] == proof
        and hist["source"] == sha((issued / "source.pb").read_bytes())
        and hist["lower"] == 628
        and hist["upper"] == 629,
        "arithmetic audit mismatch",
    )
    replay = json.loads((issued / "replay.json").read_bytes())
    require(
        replay["proof"] == proof
        and replay["receipt"]["accepted"] == "1"
        and replay["receipt"]["lower_bound"] == "628",
        "native audit mismatch",
    )
    routes = {}

    def visit(t, path):
        if type(t[0]) is int:
            visit(t[2], path + "L")
            visit(t[3], path + "R")
        else:
            routes[path] = {i for i, n in t if n > 0}

    visit(json.loads((root / "last.tree").read_bytes()), "")
    require(set(routes) == {x["route"] for x in hist["leaves"]}, "routing")
    all_rows = set.union(*routes.values())
    start = 0
    stats = {}
    for s in (
        "base",
        "tight",
        "union",
        "triad",
        "pass2",
        "pass3",
        "wedge",
        "pass4",
        "pass5",
        "pass6",
    ):
        end = json.loads((root / (s + ".info")).read_bytes())["rows"]
        ids = {q for q in all_rows if start <= q < end}
        stats[s] = {
            "used": len(ids),
            "leaves": sum(bool(ids & t) for t in routes.values()),
        }
        start = end
    floor = min(Fraction(z["bound"]) for z in hist["leaves"])
    require(
        floor > 627
        and len(routes) == 467
        and stats["pass6"] == {"used": 29, "leaves": 144},
        "tree bound",
    )
    (root / "cross.json").write_bytes(
        encode({"repairs": len(seen), "stages": stats, "minimum": str(floor)})
    )
    print("verified", len(seen), len(routes), floor, stats["pass6"])


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("root", type=Path)
    verify(cli.parse_args().root)
