"""Check saved face ceilings and every shape debit without solving another LP."""

import argparse
import json
from fractions import Fraction as Q
from math import ceil
from pathlib import Path

from adapt_face import record
from adapt_face_bank import CASES, PREVIOUS, add, load, spec_for
from adapt_face_check import verify_dual
from adapt_separate_trial import audit
from flow_records import read, require, sha, verify


def check(case, face, out, binary, bank):
    folder = face / case
    ledger, rows, old = bank
    spec = spec_for(case)
    dual = json.loads((folder / "dual.json").read_text())
    goal = Q(old["total"])
    require(Q(dual["total"]) == goal, "different old and extended LP value")
    inputs = json.loads((folder / "inputs.json").read_text())
    old_shapes = json.loads(
        read(PREVIOUS / "records-pool" / case / "shapes.json", inputs["previous"])
    )
    raw = (folder / "shapes.json").read_bytes()
    shapes = json.loads(raw)
    require(shapes[: len(old_shapes)] == old_shapes, "lost or reordered initial slate")
    before = len(rows)
    add(rows, shapes)
    require(len(rows) == before + len(shapes), "duplicate or missing shape")
    verify_dual(ledger, rows, dual["point"], goal)
    proof_sha = sha((folder / "proof.txt").read_bytes())
    result = verify(
        face, binary, out, spec, case, spec["lower_source_file_sha256"], proof_sha
    )
    require(result["lower"] == ceil(goal), "wrong record")
    stats = audit(folder / "source.pb", [shapes])
    require(sum(s[1] for s in stats) == len(shapes), "unchecked shapes")
    report = {
        "case": case,
        "rows": len(rows),
        "checked": stats,
        "shapes": len(shapes),
        "digest": sha(raw),
        "total": str(goal),
        "replay": result,
    }
    record(out / f"{case}.json", report)
    print(case, len(shapes), stats, result["lower"], flush=True)


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("face", type=Path)
    cli.add_argument("out", type=Path)
    cli.add_argument("--binary", type=Path, default=PREVIOUS / "build2/larch3")
    args = cli.parse_args()
    args.out.mkdir(parents=True)
    (args.out / "logs").mkdir()
    for c in CASES:
        check(c, args.face, args.out, args.binary.resolve(), load(c, args.out))
