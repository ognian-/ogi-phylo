"""Reopen the original d10 bank with hard P7 recipes."""

import argparse
import json
import subprocess
from pathlib import Path

from active_parity import inputs
from alternatives_cover_reference import SITES
from memory_parity_merge import parse, require


def extend(parent, claims):
    base, primitives, cuts = parse(parent)
    for row, debit in claims:
        terms = " ".join(f"{i} 1" for i in row)
        labels = " ".join(f"{i + 1} 1" for i in row)
        primitives.append(
            (
                f"R {debit} 1 {len(row)} {terms}".encode(),
                f"P 7 {debit} {len(row)} {labels}".encode(),
            )
        )
    coeff, recipe = zip(*(primitives + cuts), strict=True)
    tag = "BANK1 " + " ".join(map(str, (*base, len(primitives), len(cuts))))
    return b"\n".join((tag.encode(), *coeff, *recipe, b""))


def run(a, label, binary, claims, accept):
    source = inputs(a.results)
    q = a.work / label
    q.mkdir(parents=True)
    for f in ("source.pb", "prior.txt", "points.txt"):
        (q / f).write_bytes((source / f).read_bytes())
    (q / "input.bank").write_bytes(extend(source / "bank.txt", claims))
    cmd = [
        binary.resolve(),
        "joint",
        "--widen-counter",
        "source.pb",
        "prior.txt",
        "out.txt",
        "16",
        "24000",
        "0",
        "300000000000",
        "4294967296",
        "600000",
        "--bank-out",
        "output.bank",
        "--bank-in",
        "input.bank",
        "--carry",
        "--devex",
        "--pivots",
        "1",
        "--converge",
        "--points",
        "points.txt",
    ]
    p = subprocess.run(
        cmd, cwd=q, text=True, capture_output=True, check=False, timeout=600
    )
    (q / "stdout").write_text(p.stdout)
    (q / "stderr").write_text(p.stderr)
    print(label, p.returncode, p.stdout[:240], p.stderr[:320], flush=True)
    if accept:
        require(
            p.returncode == 0
            and (q / "output.bank").read_bytes() == (q / "input.bank").read_bytes(),
            "checkpoint replay",
        )
    else:
        require(
            p.returncode == 2
            and "network projection target not established" in p.stderr
            and not (q / "output.bank").exists()
            and not (q / "out.txt").exists(),
            "invalid bank accepted",
        )


def audit(a):
    old = a.results / "atg-alternatives.IorJGfXi/release/final/bin/larch3"
    rows = json.loads((a.growth / "lift-offers.json").read_text())
    run(a, "control", old, [(SITES, 64)], False)
    run(a, "row", a.binary, [(SITES, 64)], True)
    run(a, "mutation", a.binary, [(SITES, 65)], False)
    run(a, "all", a.binary, rows, True)


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("work", type=Path)
    cli.add_argument("results", type=Path)
    cli.add_argument("growth", type=Path)
    cli.add_argument("binary", type=Path)
    audit(cli.parse_args())
