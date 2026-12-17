"""Limit each paid projection pair to a single cycle at unchanged charges."""

import argparse
import re
import subprocess
from fractions import Fraction
from math import ceil
from pathlib import Path

from construct_records import require


def cap(receipt):
    lines = receipt.splitlines(True)
    begin = next(
        i for i, row in enumerate(lines) if row.startswith("topology_certify S ")
    )
    h = dict(word.split("=") for word in lines[begin].split()[2:])
    loss = Fraction(0)
    require(h["proof_version"] == "5" and h["hybrid_prime"] == "0", "nonlinear receipt")
    for i, line in enumerate(lines):
        if line.startswith("topology_certify_hybrid ") and " kind=r " in line:
            row = dict(word.split("=") for word in line.split()[2:])
            rank = int(row["index"])
            loss += Fraction(int(row["n"]), int(row["d"])) * (rank - 1)
            lines[i] = line.replace(f" index={rank} ", " index=1 ")
    total = Fraction(int(h["hybrid_numerator"]), int(h["hybrid_denominator"])) - loss
    score = ceil(total)
    require(int(h["hybrid_prior"]) < score < int(h["upper_bound"]), "endpoint")
    for key, value in [
        ("hybrid_numerator", total.numerator),
        ("hybrid_denominator", total.denominator),
        ("hybrid_lower", score),
        ("lower_bound", score),
        ("gap", int(h["upper_bound"]) - score),
    ]:
        lines[begin], n = re.subn(rf" {key}=\d+ ", f" {key}={value} ", lines[begin])
        require(n == 1, "receipt header")
    return "".join(lines), loss, total


def main(a):
    receipt, loss, total = cap((a.start / "proof.txt").read_text())
    a.out.mkdir()
    for name in ["source.pb", "verify.l3"]:
        (a.out / name).write_bytes((a.start / name).read_bytes())
    (a.out / "proof.txt").write_text(receipt)
    print("loss", loss, "total", total, flush=True)
    p = subprocess.run(
        [a.binary.resolve(), "--script-mode", "submission", "--script", "verify.l3"],
        cwd=a.out,
        stdout=subprocess.PIPE,
        stderr=subprocess.STDOUT,
        check=False,
    )
    (a.out / "verify.log").write_bytes(p.stdout)
    print(p.stdout.decode(), flush=True)
    require(
        p.returncode == 0
        and b"accepted=1" in p.stdout
        and f"lower_bound={ceil(total)} ".encode() in p.stdout,
        "rank control rejected",
    )


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("start", type=Path)
    cli.add_argument("out", type=Path)
    cli.add_argument("binary", type=Path)
    main(cli.parse_args())
