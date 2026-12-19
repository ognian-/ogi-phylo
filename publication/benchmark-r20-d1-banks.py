#!/usr/bin/env python3
"""Make d1 diagnostic BANK1 variants from the verified R19 exports."""
import csv
import hashlib
import sys
from pathlib import Path


def load(path, count, cuts, digest):
    data = path.read_bytes()
    assert hashlib.sha256(data).hexdigest() == digest
    lines = data.decode("ascii").splitlines()
    assert lines[0] == f"BANK1 10649 21409 4934 {count} {cuts}"
    boundary = 1 + count + cuts
    rows, recipes = lines[1:boundary], lines[boundary:]
    assert len(rows) == len(recipes) == count + cuts
    return list(zip(rows[:count], recipes[:count])), list(zip(rows[count:], recipes[count:]))


def select(base, full, mode):
    # Prefix recipes stay in the same order. Only primitive operands can
    # enter K rows. Removing any one operand makes that cut ineligible.
    p, c = base
    fp, fc = full
    assert fp[:len(p)] == p and fc[:len(c)] == c
    remap, kept = {}, []
    shapes = incidence = 0
    for i, row in enumerate(fp):
        if i >= len(p):
            kind = int(row[1].split()[1])
            assert kind in (3, 4)
            if kind == 3:
                if "i" not in mode:
                    continue
                incidence += 1
            if kind == 4:
                if "s" not in mode:
                    continue
                _, _, tips, count, *inputs = row[1].split()
                assert len(inputs) == 2 * int(count)
                weights = [int(x) for x in inputs[2 * int(tips) + 1::2]]
                if "2" in mode and len(weights) > 2:
                    continue
                if "3" in mode and len(weights) > 3:
                    continue
                if "u" in mode and max(weights) > 1:
                    continue
                shapes += 1
        remap[i] = len(kept)
        kept.append(row)
    retained = c[:]
    if "c" in mode:
        for coeff, cut in fc[len(c):]:
            tag, divisor, count, *inputs = cut.split()
            assert tag == "K" and len(inputs) == 2 * int(count)
            if not all(int(x) in remap for x in inputs[::2]):
                continue
            inputs[::2] = [str(remap[int(x)]) for x in inputs[::2]]
            retained.append((coeff, " ".join([tag, divisor, count, *inputs])))
    rows, recipes = zip(*(kept + retained))
    data = "\n".join([f"BANK1 10649 21409 4934 {len(kept)} {len(retained)}", *rows, *recipes, ""]).encode("ascii")
    return data, (shapes, incidence, len(retained) - len(c), len(kept) + len(retained))


if __name__ == "__main__":
    if len(sys.argv) != 3 or not __debug__:
        sys.exit("usage: benchmark-r20-d1-banks.py CATALOG NEW_DIRECTORY")
    source, dest = map(Path, sys.argv[1:])
    base = load(source / "classic/run/BANK1", 17731, 546, "7174068b0ac6d4cf596637f27ab9faa406f744034d23f42d7533acaa8a5a153d")
    full = load(source / "classic-old-cold-transfer/run/BANK1", 18345, 593,
                "60939bfa2a1c7c76f7d8b49b7ce2bc06cad526086a61f481a65ead80d3c30a7e")
    dest.mkdir()
    with (dest / "manifest.tsv").open("x") as out:
        report = csv.writer(out, delimiter="\t", lineterminator="\n")
        report.writerow("trial shapes incidence eligible_cuts rows sha256".split())
        for name, mode in (("shapes", "s"), ("shapes-incidence", "si"), ("shapes-cuts", "sc"),
                           ("full", "sic"), ("incidence", "i"), ("pairs", "s2"),
                           ("unit-triples", "s3u"), ("all-triples", "s3")):
            data, counts = select(base, full, mode)
            if name == "full":
                assert data == (source / "classic-old-cold-transfer/run/BANK1").read_bytes()
            (dest / (name + ".bank")).write_bytes(data)
            report.writerow([name, *counts, hashlib.sha256(data).hexdigest()])
