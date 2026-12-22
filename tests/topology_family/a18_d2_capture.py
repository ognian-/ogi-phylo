#!/usr/bin/env python3
"""Reconstruct every junction and project A16/A17 prerequisites independently."""
import argparse
import json
from pathlib import Path
import sys

from a17_d2 import cover, d
from a17_d2_spectrum import intersection
from optimal import check
from projections import records


def collect(args):
    prior = args.run/"all"
    ledger = {int(r["box"]): list(map(int, r.values())) for r in records(prior/"coarsen-cover.tsv")}
    old_price, old_solve, old_pairs = d.verify_prices, d.solve, d.verify_pairs
    current, inputs = {}, {}

    def solve(a, b, record, prices, pairs):
        current.update(record=record, forbidden=b)
        return old_solve(a, b, record, prices, pairs)

    def prices(rows, receipts, wide, tree, local):
        winners = old_price(rows, receipts, wide, tree, local)
        r = current["record"]
        box = int(r["box"])
        if r["branch"] == "root":
            def probe(parts, factor, probes, events, target):
                inputs[box] = dict(parts=list(parts.items()), factor=factor,
                                   probes=[[s, m, sorted(v)] for s, (m, v) in probes.items()],
                                   events=[(x, list(values.items())) for x, values in events.items()],
                                   target=target, upper=ledger[box][-1])

            row = cover(box, tree, current["forbidden"], wide, local, winners, int(r["upper"]), probe=probe)
            check(row == ledger[box], "changed cover")
        return winners

    def pairs(receipts, units, answers, winners, prohibited):
        if next(iter(receipts.values()))["branch"] == "root":
            intersection(args, prior, units, winners)
        return old_pairs(receipts, units, answers, winners, prohibited)

    d.solve, d.verify_prices, d.verify_pairs = solve, prices, pairs
    sys.argv = ["audit", str(args.data), str(prior)]
    d.main()
    check(inputs.keys() == ledger.keys() and len(inputs) == 97, "missing boxes")
    (args.out/"anchors.json").write_text(json.dumps(inputs, separators=(",", ":"), sort_keys=True)+"\n")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("data", type=Path)
    parser.add_argument("out", type=Path)
    args = parser.parse_args()
    args.run = args.data/"larch3-A17-B17.qrfvZtIE/d2-fixed"
    collect(args)
