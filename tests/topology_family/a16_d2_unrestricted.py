#!/usr/bin/env python3
"""Independent extension of A16's directed relations to unconditional optima."""
import argparse
from collections import Counter
from itertools import combinations
from math import prod
from pathlib import Path
import sys

import a15_d2 as d
import a16_d2 as audit
from a15_d2_report import table
from grammar import PUBLICATION
from optimal import check
from projections import records
from strassen_d2 import possible


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("data", type=Path)
    parser.add_argument("path", type=Path)
    parser.add_argument("out", type=Path)
    args = parser.parse_args()
    audit.prior = args.path
    units, source, ban = audit.project_source(args.data, True)
    n = len(units)
    req = source - ban
    for m in sorted(req-{(1 << n)-1}):
        if max(map(len, d.parts(n, req-{m}).values())) <= 10:
            req -= {m}
    local = d.count(n, set(), ban)
    residual = d.count(n, req, ban)
    focus, = (r for r in records(args.path/"interfaces.tsv") if r["box"] == "107" and r["branch"] == "root")
    exts = [r for r in records(args.path/"witness-exteriors.tsv") if r["domain"] == "released"]
    check(len(exts) == 3 and all(int(r["score"]) > 493 and len(req) == int(r["required"])
                                 and len(ban) == int(r["banned"]) for r in exts), "no strict exclusion")
    previous, = (r for r in records(PUBLICATION/"A15-B15/d2-bounds.tsv") if r["scope"] == "with_A14_99")
    first = int(previous["A15"])
    directions = {(int(r["slot"]), int(r["first"]), int(r["second"])): r
                  for r in records(args.path/"witness-moments.tsv") if r["domain"] == "relaxed"}
    result = []

    class Done(Exception):
        pass

    def scan(receipts, rows, answers, winners, bans):
        check(next(iter(receipts.values()))["branch"] == "root" and bans == ban, "wrong panel")
        ways = prod(sum(u.values()) for u in rows) * sum(v for _, _, v in winners.values())
        check(local * ways == int(focus["upper"]), "incorrect full mass")
        drop = residual*ways
        check(0 < drop < int(focus["upper"]), "invalid exclusion")
        table(args.out/"d2-subdomain.tsv", "local_junction released_junction multiplicity A15 excluded combined",
              [(local, residual, ways, first, drop, first-drop)])
        for slot, bucket in enumerate(rows):
            if len(bucket) == 1:
                continue
            cut = units[slot]
            sites = d.difference(tuple(m for _, m in bucket))
            # The entire named complement is an unresolved junction. It
            # contains the reference and every tip outside the tested cut.
            domains = {s: possible([(x,) for j, x in enumerate(d.cols[s])
                                    if not j or not (cut >> (j-1) & 1)]) for s in sites}
            lo = d.bounds(bucket, domains)
            for i, j in combinations(range(len(bucket)), 2):
                a, b = lo[i][j], -lo[j][i]
                r = directions[slot, i, j]
                x, y = bool(int(r["loss_to_second"])), bool(int(r["loss_to_first"]))
                check(not (x and a >= 0 or y and b <= 0), "invalid product certificate")
                status = ("equal" if a == b == 0 else
                          "proper_subset" if y and a >= 0 else "proper_superset" if x and b <= 0 else
                          "different" if x or y else
                          "subset" if a >= 0 else "superset" if b <= 0 else "open")
                result.append((slot, i, j, a, b, int(x), int(y), status))
        raise Done

    d.verify_pairs = scan
    sys.argv = ["audit", str(args.data), str(args.path), "--focus-only"]
    try:
        d.main()
    except Done:
        pass
    check(len(result) == len(directions) == 101, "incomplete comparisons")
    table(args.out/"d2-unrestricted.tsv", "slot first second min max first_only second_only acceptance", result)
    print(Counter(r[-1] for r in result), "excluded fraction", residual/local)


if __name__ == "__main__":
    main()
