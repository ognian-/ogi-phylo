"""Reissue an unchanged v5 receipt with an unpriced triple exclusion panel."""

import argparse
import json
from pathlib import Path

import numpy as np
from bundles_integer_audit import replay
from construct_records import encode, require
from construct_records_bank import decode
from reach_records import attach_weights
from response_proof import audit
from turns_triple_receipt import attach_triples


def check(args):
    prior = (args.base / "proof.txt").read_text()
    n = int(prior.split(" weight_rows=")[1].split()[0])
    extra = {}
    triples = []
    rows = json.loads(args.offers.read_text())[: args.limit]
    for parts, ds, r in rows:
        ids = []
        for ss, d in zip(parts, ds, strict=True):
            key = tuple(ss)
            require(extra.setdefault(key, d) == d, "projection")
            ids.append(n + list(extra).index(key))
        triples.append([r, *sorted(ids), 0, 1])
    print("extra", len(extra), "claims", len(triples), flush=True)
    stats = {}
    for path in args.points:
        p = decode(path.read_bytes(), b"POINTS2")
        scores = np.array(
            [
                p[:, [v for group in parts for v in group]].sum(1) - sum(ds) - r
                for parts, ds, r in rows
            ]
        )
        stats[path.name] = (scores < 0).sum(axis=0).tolist()
        print(path.name, stats[path.name], flush=True)
    require(stats["full2.point"] == [len(rows)] and rows, "full2 survivor")
    receipt = attach_triples(attach_weights(prior, extra, n), triples)
    out = args.out
    out.mkdir(exist_ok=False)
    (out / "proof.txt").write_text(receipt)
    for name in ["source.pb", "verify.l3"]:
        (out / name).write_bytes((args.base / name).read_bytes())
    report = replay(out, args.binary)
    grade = audit(out / "source.pb", out / "proof.txt")
    require(grade["lower"] == int(report["receipt"]["lower_bound"]) == 627, "replay")
    (out / "replay.json").write_bytes(encode(dict(report, audit=grade, misses=stats)))


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("base", type=Path)
    cli.add_argument("offers", type=Path)
    cli.add_argument("out", type=Path)
    cli.add_argument("binary", type=Path)
    cli.add_argument("points", nargs="+", type=Path)
    cli.add_argument("--limit", type=int)
    check(cli.parse_args())
