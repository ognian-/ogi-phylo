#!/usr/bin/env python3
"""Replay d2's A17 cover and the four broadening experiments from A16 inputs."""
import argparse
import json
from collections import Counter
from functools import reduce
from itertools import combinations
from math import prod
from operator import or_
from pathlib import Path
import sys

import a15_d2 as d
import a16_d2 as audit
from optimal import check
from projections import records


def cover(box, tree, forbidden, wide, local, outside, prior, ceiling=493, probe=None):
    # Reconstruct the unpriced part of the junction. Opaque paid child
    # responses, regardless of the number of tips, each take one position.
    def flatten(c):
        if c in local or c not in tree:
            return [c]
        return [v for k in tree[c] for v in flatten(k)]

    units = flatten(wide)
    n = len(units)

    def project(x):
        if x & wide != x or any(x & t not in (0, t) for t in units):
            return 0
        return sum(1 << j for j, t in enumerate(units) if x & t)

    req = {project(m) for m in tree} - {0} - {1 << j for j in range(n)}
    bans = {project(m) for m in forbidden} - {0}
    parts = d.parts(n, req)
    inner = [local.get(t) or {(0, d.fitch.leaves[t]): 1} for t in units]
    factor = prod(sum(u.values()) for u in inner) * sum(v for _, _, v in outside)
    check(factor * d.count(n, req, bans) == prior, "wrong contracted mass")
    menus = [[(a, d.unpack(x)) for a, x in u] for u in inner]
    menus.append([(a, d.unpack(x)) for a, x, _ in outside])
    base = sum(min(a for a, _ in choices) for choices in menus)
    forced = 0
    events = {x: Counter() for x in req}
    probes = {}
    charged = 0
    for s in range(len(d.cols)):
        masks = [reduce(or_, (m[s] for _, m in u)) for u in menus]
        if reduce(or_, masks).bit_count() < 2:
            continue
        floor = min(k.bit_count() - 1 for k in range(1, 16) if all(k & t for t in masks))
        base += floor
        if floor != 1:
            continue
        if probe:
            probes[s+1] = masks, set()
        candidates = set()
        optional = True
        for a, b in combinations((1, 2, 4, 8), 2):
            if not all(t & (a | b) for t in masks):
                continue
            mandatory = sum(1 << j for j, t in enumerate(masks) if not t & b)
            ties = [j for j, t in enumerate(masks) if t & a and t & b]
            if (mandatory.bit_count() < 2 or mandatory.bit_count() + len(ties) > n - 1
                    or len(ties) > 7):
                optional = False
                break
            for bits in range(1 << len(ties)):
                u = mandatory | sum(1 << p for j, p in enumerate(ties) if bits >> j & 1)
                if u >> n:
                    u ^= (1 << (n+1)) - 1
                if u in req:
                    optional = False
                if u not in bans and all(z & u in (0, u, z) for z in req):
                    candidates.add(u)
        if not optional:
            continue
        if not candidates:
            forced += 1
            base += 1
            continue
        charged += 1
        if probe:
            probes[s+1] = masks, candidates
        for u in candidates:
            owner = min((z for z in req if z & u == u), key=int.bit_count)
            events[owner][u] += 1

    target = max(0, charged + base - ceiling)
    if probe:
        probe(parts, factor, probes, events, target)
    contributions = Counter({0: factor})
    for owner, ch in parts.items():
        degree = len(ch)
        subsets = Counter({(0, 0): 1})
        for v in events[owner].values():
            for (k, t), c in list(subsets.items()):
                if k < min(target, degree - 2):
                    subsets[k+1, t+v] += c
        local_counts = Counter()
        for (k, t), c in subsets.items():
            local_counts[t] += c * prod(range(1, 2*(degree-k)-2, 2))
        old, contributions = contributions, Counter()
        for x, u in old.items():
            for y, v in local_counts.items():
                contributions[x+y] += u*v
    estimate = sum(v for k, v in contributions.items() if k >= target) if base <= ceiling else 0
    return [box, n, len(req), len(outside), base, forced, charged, sum(map(len, events.values())),
            target, prior, estimate, min(prior, estimate)]


def plans(source, bans, moments):
    weight = Counter(int(r["slot"]) for r in moments
                     if r["domain"] == "relaxed" and (int(r["loss_to_first"]) or int(r["loss_to_second"])))
    loss = {m: sum(v for j, v in weight.items() if m >> j & 1) for m in source}

    def release(guided, blocked):
        req = source - blocked
        for c in sorted(req - {max(source)}, key=lambda m: (-loss[m] if guided else 0, m)):
            if max(map(len, d.parts(88, req - {c}).values())) <= 12:
                req.remove(c)
        return req

    address = release(False, set())
    guided = release(True, set())
    return loss, {"address": address, "loss": guided, "meet": guided | address,
                  "banned": release(True, bans)}


def oracle(data, prior):
    old_price, old_solve, old_pairs = d.verify_prices, d.solve, d.verify_pairs
    audit.prior = prior
    _, source, bans = audit.project_source(data, True)
    loss, policies = plans(source, bans, records(prior/"witness-moments.tsv"))
    audit.charts, audit.moments = [], []
    covers, decisions = [], []
    args = {}

    def solve(a, b, record, prices, pairs):
        args.update(bans=b, record=record)
        return old_solve(a, b, record, prices, pairs)

    def prices(rows, ledger, wide, tree, units):
        survivors = old_price(rows, ledger, wide, tree, units)
        r = args["record"]
        if r["branch"] == "root":
            covers.append(cover(int(r["box"]), tree, args["bans"], wide, units, survivors,
                                int(r["upper"])))
        return survivors

    def pairs(receipts, units, answers, winners, prohibited):
        if next(iter(receipts.values()))["branch"] == "root":
            check(prohibited == bans, "wrong root prohibitions")
            shared = {}
            for name, req in policies.items():
                for j, x in enumerate(sorted(source)):
                    decisions.append([name, j, x >> 64, x % (1 << 64), loss[x], int(x in req)])
                blocked = bans if name == "banned" else set()
                audit.restricted(name, req, blocked, units, winners, dominance=True, shared=shared)
        return old_pairs(receipts, units, answers, winners, prohibited)

    d.solve, d.verify_prices, d.verify_pairs = solve, prices, pairs
    sys.argv = ["audit", str(data), str(prior)]
    d.main()
    check(len(covers) == 97 and len(audit.charts) == 12 and len(audit.moments) == 404, "missing tests")
    return dict(cover=covers, requirements=decisions, exteriors=audit.charts, moments=audit.moments)


def verify(path, prior, expected):
    for name in ("interfaces.tsv", "interfaces-prices.tsv", "interfaces-pairs.tsv", "interfaces.json",
                 "block-closure.tsv", "block-required.tsv", "witness-baselines.tsv", "witness-scores.tsv",
                 "witness-moments.tsv", "witness-exteriors.tsv", "witnesses.json"):
        check((path/name).read_bytes() == (prior/name).read_bytes(), "changed A16 premise "+name)
    for name in ("cover", "requirements", "moments", "exteriors"):
        actual = []
        for raw in records(path/("coarsen-"+name+".tsv")):
            if name == "moments":
                check(raw.pop("box") == "107", "wrong focus")
            if name == "exteriors":
                del raw["links"], raw["contexts"]
            actual.append([v if k in {"branch", "domain"} else None if v == "-" else int(v)
                           for k, v in raw.items()])
        check(sorted(actual) == sorted(expected[name]), "incorrect "+name+" ledger")
    print("verified 97 covers, four coarsenings, 12 exterior counts, 404 directed pairs")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("data", type=Path)
    parser.add_argument("out", type=Path, nargs="?")
    mode = parser.add_mutually_exclusive_group()
    mode.add_argument("--emit", type=Path)
    mode.add_argument("--read", type=Path)
    args = parser.parse_args()
    prior = args.data/"larch3-A16-B16.MlbTX4vQ/d2/all"
    expected = json.loads(args.read.read_text()) if args.read else oracle(args.data, prior)
    if args.emit:
        args.emit.write_text(json.dumps(expected, separators=(",", ":"), sort_keys=True)+"\n")
    if args.out:
        verify(args.out, prior, expected)


if __name__ == "__main__":
    main()
