"""Append zero-mass exploratory triples and check them against the real native source."""

import argparse
import json
from pathlib import Path

from alternatives_dual import save
from bundles_integer_audit import replay
from construct_records import require
from reach_records import attach_weights
from response_proof import audit
from turns_triple_receipt import attach_triples


def verify(old, offers, out):
    base = old / "triples/pass3"
    source = (base / "proof.txt").read_text()
    n = int(source.split(" weight_rows=")[1].split()[0])
    extra = {}
    triples = []
    for groups, ds, r in offers:
        ids = []
        for part, cost in zip(groups, ds, strict=True):
            support = tuple(part)
            require(
                extra.setdefault(support, cost) == cost and cost > 0, "unambiguous cost"
            )
            ids.append(n + list(extra).index(support))
        triples.append([r, *sorted(ids), 0, 1])
    require(len(triples) > 0, "offers")
    receipt = attach_triples(attach_weights(source, extra, n), triples)
    out.mkdir(exist_ok=False, parents=True)
    (out / "proof.txt").write_text(receipt)
    for name in ["source.pb", "verify.l3"]:
        (out / name).write_bytes((base / name).read_bytes())
    report = replay(out, old / "release/install/bin/larch3")
    grade = audit(out / "source.pb", out / "proof.txt")
    require(
        grade["lower"] == int(report["receipt"]["lower_bound"]) == 627,
        "prior verification",
    )
    save(
        out / "check.json",
        dict(report, audit=grade, weights=len(extra), triples=len(triples)),
    )
    print(
        "verified",
        out.name,
        len(extra),
        len(triples),
        report["receipt"]["work"],
        flush=True,
    )


if __name__ == "__main__":
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("parent", type=Path)
    p.add_argument("offers", type=Path)
    p.add_argument("out", type=Path)
    a = p.parse_args()
    verify(a.parent, json.loads(a.offers.read_bytes()), a.out)
