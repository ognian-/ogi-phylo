"""Hold hybrid capacity prices fixed and remove attachment or incidence gains."""

import argparse
import hashlib
import math
import re
import subprocess
from collections import Counter
from fractions import Fraction
from pathlib import Path

from memory_parity_merge import require

ORIGINAL = "01ed3a57246472b2a2d3e90d83ca2692ee2967313a51714f13c32a308038fb94"
LOSS = {791: 1, 795: 3, 796: 2, 797: 3, 798: 3, 799: 1}
TOTAL = Fraction(6252834812869, 10**10)


def revise(raw, lowered, remove_cycles):
    lines = raw.splitlines(True)
    hybrid = []
    amount = Counter()
    cycles = Fraction()
    weight = {}
    for i, line in enumerate(lines):
        if line.startswith("topology_certify_weight_row "):
            weight[int(re.search(r" ordinal=(\d+) ", line)[1])] = i
        if not line.startswith("topology_certify_hybrid "):
            continue
        row = dict(word.split("=") for word in line.split()[2:])
        hybrid.append((i, row))
        value = Fraction(int(row["n"]), int(row["d"]))
        if row["kind"] == "r":
            cycles += value * int(row["index"])
            for anchor in map(int, row["terms"].split(":")):
                amount[anchor] += value
        if row["kind"] == "w":
            amount[int(row["index"])] += value
    charge = TOTAL
    for ordinal, cost in lowered.items():
        charge -= cost * amount[ordinal]
        i = weight[ordinal]
        numerator = int(re.search(r" numerator=(\d+) ", lines[i])[1])
        lines[i] = lines[i].replace(
            f" numerator={numerator} ", f" numerator={numerator - cost} "
        )
    if remove_cycles:
        charge -= cycles
        # Every incident coefficient is moved onto the same two earlier
        # projections, keeping all site usages exactly unchanged.
        retained = []
        for i, row in hybrid:
            if row["kind"] == "q":
                retained.append(lines[i].split(" kind=")[1])
            lines[i] = ""
        for anchor, value in sorted(amount.items()):
            retained.append(
                f"w index={anchor} n={value.numerator} d={value.denominator}\n"
            )
        lines[hybrid[0][0]] = "".join(
            f"topology_certify_hybrid S ordinal={i} kind={r}"
            for i, r in enumerate(retained)
        )
        lines[1] = lines[1].replace(
            f" hybrid_rows={len(hybrid)} ", f" hybrid_rows={len(retained)} "
        )
    score = math.ceil(charge)
    for k, j in {
        "hybrid_numerator": charge.numerator,
        "hybrid_denominator": charge.denominator,
        "hybrid_lower": score,
        "lower_bound": score,
        "gap": 629 - score,
    }.items():
        lines[1], n = re.subn(rf" {k}=\d+ ", f" {k}={j} ", lines[1])
        require(n == 1, "receipt header changed")
    return "".join(lines), charge


def run(a, label, binary, discounts, remove_cycles, valid):
    source = a.root / "growth/joined-626"
    raw = (source / "proof.txt").read_bytes()
    require(hashlib.sha256(raw).hexdigest() == ORIGINAL, "unexpected joined packing")
    text, charge = revise(raw.decode(), discounts, remove_cycles)
    dest = a.work / label
    dest.mkdir(parents=True)
    (dest / "proof.txt").write_text(text)
    for f in ("source.pb", "verify.l3"):
        (dest / f).write_bytes((source / f).read_bytes())
    p = subprocess.run(
        [binary.resolve(), "--script-mode", "submission", "--script", "verify.l3"],
        cwd=dest,
        text=True,
        capture_output=True,
        timeout=600,
        check=False,
    )
    log = p.stdout + p.stderr
    (dest / "verify.log").write_text(log)
    print(label, charge, float(charge), p.returncode, log, flush=True)
    if valid:
        require(
            p.returncode == 0
            and "accepted=1" in log
            and f"lower_bound={math.ceil(charge)} " in log,
            "discounted receipt rejected",
        )
    else:
        require(
            p.returncode
            and "accepted=0 code=6" in log
            and "weighted projection goal did not replay" in log,
            "legacy projection unexpectedly accepted",
        )


def audit(a):
    old = a.root.parent / "atg-alternatives.IorJGfXi/release/final/bin/larch3"
    middle = a.root / "release/attachment/bin/larch3"
    final = a.root / "release/cycle/bin/larch3"
    run(a, "neither", old, LOSS, True, True)
    run(a, "attachment", middle, {}, True, True)
    run(a, "cycles", final, LOSS, False, True)
    run(a, "both", final, {}, False, True)
    for key, value in LOSS.items():
        run(a, f"next-{key}", old, {**LOSS, key: value - 1}, True, False)


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("work", type=Path)
    cli.add_argument("root", type=Path)
    audit(cli.parse_args())
