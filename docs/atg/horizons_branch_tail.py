"""Recheck the sampled residual profiles that survive an external physical menu."""

from argparse import ArgumentParser
from pathlib import Path

import numpy as np
from construct_records import encode, require, sha
from horizons_branch_roster import domain
from stitches_branch import output, read
from turns_branch import load


def run(a):
    x = domain(a.previous)
    flags = np.loadtxt(a.gate, dtype=np.int64, usecols=0)
    require(flags.shape == (len(x),) and 0 <= min(flags) <= max(flags) <= 667, "gate")
    roster = read(a.root / "nearest5.json")
    result = {"gate": sha(a.gate.read_bytes())}
    for k in ("broad", "eligible"):
        ids = [i for i in roster[k] if flags[i] == 0]
        result[k] = ids
        print(k, len(ids), flush=True)
    b, _ = load(a.root / "final")
    full = x[result["broad"]]
    for j in range(0, len(full), 8):
        require((b.verify(full[j : j + 8]) == 628).all(), "full-bank replay")
    result["verified_rows"] = len(b.rhs)
    print("verified", len(full), len(b.rhs), flush=True)
    output(a.out, full)
    a.out.with_suffix(".json").write_bytes(encode(result))


if __name__ == "__main__":
    cli = ArgumentParser(description=__doc__)
    for k in ("previous", "root", "gate", "out"):
        cli.add_argument(k, type=Path)
    run(cli.parse_args())
