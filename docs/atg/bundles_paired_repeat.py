"""Cross-check both 128-call runs, including receipt length charges."""

import argparse
import json
import re
from pathlib import Path

from construct_records import require, tab

TIMING = re.compile(
    rb"(?<!\S)(elapsed_ns|first_floor_ns|multiblock_elapsed_ns|millis_limit)=\d+(?=\s|$)"
)


def normalize(root, row):
    run = root / row["case"] / row["mode"] / "run"
    proofs = [
        e
        for e in map(json.loads, (run / "LEDGER.jsonl").read_text().splitlines())
        if e["event"] == "proof"
    ]
    require(sum(e["verify_work"] for e in proofs) == int(row["verify"]), run)
    fixed = {
        k: v
        for k, v in row.items()
        if k not in ("paid_cpu", "replay_cpu", "peak_kib", "receipt")
    }
    # The verifier meters the bytes it parses. A cap, or no invocation,
    # leaves the charge independent of the number of decimal time digits.
    items = []
    deduction = 0
    for event in proofs:
        raw = (run / event["dir"] / "proof.txt").read_bytes()
        canonical = TIMING.sub(rb"\1=0", raw)
        charge = event["verify_work"]
        if 0 < charge < event["verify_allowance"]:
            shift = 2 * (len(raw) - len(canonical))
            charge -= shift
            deduction += shift
        items.append((event["stop"], event["verified"], charge, canonical))
    for k in ("verify", "work", "work_with_pair"):
        fixed[k] = int(fixed[k]) - deduction
    return fixed, items


def check(root):
    a, b = root / "verified", root / "release-all"
    rows = tab((a / "native.tsv").read_bytes())
    require(len({(r["case"], r["mode"]) for r in rows}) == len(rows) == 128, "roster")
    delta = 0
    for x, y in zip(rows, tab((b / "native.tsv").read_bytes()), strict=True):
        require(normalize(a, x) == normalize(b, y), (x["case"], x["mode"]))
        delta += int(x["verify"]) - int(y["verify"])
    print(len(rows), "matched calls, verification work difference", delta)


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("paired", type=Path)
    check(cli.parse_args().paired)
