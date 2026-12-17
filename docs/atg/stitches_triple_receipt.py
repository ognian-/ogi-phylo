"""Append incompatible split claims as unpriced rows while preserving a previous v5 payment."""

import argparse
import json
from pathlib import Path

from bundles_integer_audit import replay
from construct_records import encode, require
from reach_records import attach_weights
from response_proof import audit
from turns_triple_receipt import attach_triples


def issue(base, rows, binary, out):
    prior = (base / "proof.txt").read_text()
    n = int(prior.split(" weight_rows=")[1].split()[0])
    extra = {}
    index = {}
    claims = []
    for parts, ds, r, kind in rows:
        require(kind == "f", "recipe")
        ids = []
        for ss, d in zip(parts, ds, strict=True):
            key = tuple(ss)
            require(extra.setdefault(key, d) == d, "projection")
            ids.append(index.setdefault(key, n + len(index)))
        require(len(set(ids)) == 3, "distinct operands")
        claims.append((r, ids[0], *sorted(ids[1:])))
    print("extra", len(extra), "claims", len(claims), flush=True)
    coded = attach_triples(
        attach_weights(prior, extra, n),
        [[r, *sorted([a, b, c]), 0, 1] for r, a, b, c in claims],
    )
    lines = coded.splitlines(True)
    pos = 0
    for i, line in enumerate(lines):
        if (
            line.startswith("topology_certify_hybrid S ")
            and " kind=t " in line
            and " n=0 " in line
        ):
            r, a, b, c = claims[pos]
            prefix = line.split(" kind=t ")[0]
            lines[i] = prefix + f" kind=f index={r} n=0 d=1 terms={a}:{b},{a}:{c}\n"
            pos += 1
    require(pos == len(claims), "probe count")
    receipt = "".join(lines)
    out.mkdir(exist_ok=False)
    (out / "proof.txt").write_text(receipt)
    for name in ["source.pb", "verify.l3"]:
        (out / name).write_bytes((base / name).read_bytes())
    report = replay(out, binary)
    grade = audit(out / "source.pb", out / "proof.txt")
    require(grade["lower"] == int(report["receipt"]["lower_bound"]) == 627, "replay")
    (out / "replay.json").write_bytes(encode(dict(report, audit=grade)))


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("base", type=Path)
    cli.add_argument("binary", type=Path)
    cli.add_argument("offers", type=Path)
    cli.add_argument("out", type=Path)
    a = cli.parse_args()
    issue(a.base, json.loads(a.offers.read_text()), a.binary, a.out)
