"""Reopen the d10 weighted receipt and enforce attachment regression tests."""

import argparse
import hashlib
import json
import re
import subprocess
from pathlib import Path

import active_parity as ap
import construct_records_bank as banks
import numpy as np
import reach_records as rr
from alternatives_cover_reference import SITES, evaluate
from memory_parity_merge import require


def verify(q, binary, base, proof, accept, work=None):
    q.mkdir()
    for f in ("source.pb", "verify.l3"):
        (q / f).write_bytes((base / f).read_bytes())
    (q / "proof.txt").write_bytes(proof)
    p = subprocess.run(
        [binary.resolve(), "--script-mode", "submission", "--script", "verify.l3"],
        cwd=q,
        text=True,
        check=False,
        capture_output=True,
        timeout=500,
    )
    log = p.stdout + p.stderr
    (q / "verify.log").write_text(log)
    print(q.name, hashlib.sha256(proof).hexdigest(), p.returncode, log, flush=True)
    if accept:
        require(
            p.returncode == 0
            and "status=verified" in log
            and "accepted=1" in log
            and "lower_bound=625 " in log,
            "positive receipt failed",
        )
        if work:
            require(f"work={work} " in log, "legacy work changed")
    else:
        require(
            p.returncode
            and "accepted=0 code=6" in log
            and "weighted projection goal did not replay" in log,
            "invalid claim credited",
        )


def audit(a):
    parent = a.results / "atg-alternatives.IorJGfXi"
    old = parent / "cover/audit"
    base = a.results / "atg-preserve.NpNf9xFy/growth/pair-625"
    raw = (base / "proof.txt").read_text()
    n = int(re.search(r" weight_rows=(\d+) ", raw).group(1))
    states = np.array(
        rr.columns(*rr.data(ap.inputs(a.results) / "source.pb")), dtype=np.uint8
    )
    require(
        (base / "source.pb").read_bytes()
        == (ap.inputs(a.results) / "source.pb").read_bytes(),
        "foreign source",
    )
    point = banks.decode((a.growth / "audit.points").read_bytes(), b"POINTS2")
    require(
        point.shape == (61, 1441) and (point[:, :667].sum(axis=1) == 250).all(),
        "challenge dimensions or score",
    )
    claims = {
        tuple(row): v
        for row, v in json.loads((a.growth / "lift-offers.json").read_text())
    }
    target = tuple(SITES)
    debit = evaluate(states)
    require(
        debit == 64 and claims.get(target) == debit and len(claims) == 8, "foreign lift"
    )
    projected = np.stack([point[:, r].sum(axis=1) - v for r, v in claims.items()])
    print(
        "lift",
        np.sum(projected < 0, axis=1).tolist(),
        "union",
        sum(projected.min(axis=0) < 0),
        "target",
        sum(point[:, target].sum(axis=1) < debit),
        flush=True,
    )

    def attach(rows):
        return rr.attach_weights(raw, rows, n).encode()

    reopened = attach({target: debit})
    require(
        reopened == (old / "unresolved/proof.txt").read_bytes(),
        "unresolved bytes differ",
    )
    verify(
        a.work / "previous", parent / "release/final/bin/larch3", base, reopened, False
    )
    verify(a.work / "unresolved", a.binary, base, reopened, True)
    verify(a.work / "overstated", a.binary, base, attach({target: debit + 1}), False)
    verify(a.work / "all-eight", a.binary, base, attach(claims), True)
    verify(a.work / "base", a.binary, base, raw.encode(), True, 1702281220)
    verify(
        a.work / "checked-0",
        a.binary,
        base,
        (old / "checked-0/proof.txt").read_bytes(),
        True,
        2830054987,
    )
    verify(
        a.work / "checked-1",
        a.binary,
        base,
        (old / "checked-1/proof.txt").read_bytes(),
        False,
    )


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("work", type=Path)
    cli.add_argument("results", type=Path)
    cli.add_argument("growth", type=Path)
    cli.add_argument("binary", type=Path)
    args = cli.parse_args()
    args.work.mkdir(exist_ok=True)
    audit(args)
