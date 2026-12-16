"""Reconstruct exact upper certificates for fixed unions of adaptive shape rows."""

import argparse
import json
from fractions import Fraction as Q
from pathlib import Path

from adapt_face import record
from adapt_face_bank import CASES, load
from adapt_face_check import decode, dual, rationalize, verify_dual
from adapt_face_lp import Face
from adapt_separate_points import informative, spread
from adapt_separate_replay import collect
from flow_records import require


def price(case, root, out, bank):
    ledger, old_rows, old = bank
    logs = root / "union" / case
    summaries = []
    sites = informative(case, ledger) if case == "d1" else None
    paths = sorted(logs.glob("dual*.json"), key=lambda p: int(p.stem[4:]))
    require(paths, "no union data")
    for i, path in reversed(list(enumerate(paths))):
        require(path.stem == f"dual{i}", "missing turn")
        data = json.loads(path.read_text())
        rows = old_rows | collect(root, case, i)
        point = {k: float(v) for k, v in decode(data["point"]).items() if v > 1e-8}
        value = Q(data["total"])
        if abs(value - Q(old["total"])) < 1e-7:
            value = Q(old["total"])
        else:
            result = json.loads((root / "replay" / case / "checked.json").read_text())
            require(result["steps"] == i, "wrong packing")
            value = Q(result["packing"])
        if sites:
            # Dense active systems can be expensive in exact arithmetic.
            # Select an alternative solution with many unit components.
            face = Face(rows, value - ledger.base)
            p = spread(face, sites)
            point = {k: v for k, v in zip(face.ids, p, strict=True) if v > 1e-8}
        top, snapped = dual(ledger, rows, point, value)
        if top != value:
            snapped = rationalize(rows, point, value, ledger.base)
        verify_dual(ledger, rows, snapped, value)
        info = {"case": case, "turn": i, "total": str(value), "rows": len(rows)}
        summaries.append(info)
        record(out / path.name, {**info, "point": snapped})
        print(info, flush=True)
    record(out / "checked.json", summaries)


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("separate", type=Path)
    cli.add_argument("out", type=Path)
    cli.add_argument("cases", choices=CASES, nargs="+")
    opts = cli.parse_args()
    for name in opts.cases:
        folder = opts.out / name
        folder.mkdir(parents=True)
        price(name, opts.separate, folder, load(name, folder))
