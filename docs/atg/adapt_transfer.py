"""Reprice the five other open structural banks with quartet conflicts and triangles."""

import argparse
from itertools import combinations
from math import ceil
from pathlib import Path
from types import SimpleNamespace

import adapt_pack
import flow_bank
import flow_records
import flow_shape_check as oracle
import hybrid
import hybrid_search
import native_hybrid
import response_proof
from adapt_face_bank import spec_for
from flow_records import require, sha
from response_records import encode

CASES = ("d2", "d6", "d7", "d8", "d10")


def columns(source, spec):
    graph = oracle.native(source)
    obs, *_ = oracle.parse_tree(graph)
    oracle.check_identity(spec, obs, graph.reference, graph.reference_id)
    ref = [1 << b"ACGT".index(x) for x in graph.reference.upper()]
    cols = [[] for _ in ref]
    for rank, name in enumerate(sorted(obs)):
        for s, mask in obs[name]:
            cols[s - 1].append(f"{rank} {mask}")
    native = SimpleNamespace(
        leaves=len(obs),
        static=[(f"{v} {len(c)}", " ".join(c)) for v, c in zip(ref, cols, strict=True)],
    )
    return adapt_pack.masks(native), native.leaves


def induced(rows, masks, n, prices):
    """Price all violated conflicts among subunit sites and cheap triangles."""
    sites = sorted(s for s in masks if prices.get(s, 0) < 1 - 1e-8)
    adjacency = {s: set() for s in sites}
    edges = {}
    for i, j in combinations(sites, 2):
        key = adapt_pack.edge(masks, n, i, j)
        if key:
            adjacency[i].add(j)
            edges[i, j] = key
            if prices.get(i, 0) + prices.get(j, 0) < 1 - 1e-8:
                rows[key] = dict(key[1][1]), 1
    count = 0
    for (i, j), ij in edges.items():
        for k in sorted(adjacency[i] & adjacency[j]):
            if sum(prices.get(s, 0) for s in (i, j, k)) >= 2 - 1e-8:
                continue
            keys = [ij, edges[j, k], edges[i, k]]
            for key in keys:
                rows[key] = dict(key[1][1]), 1
            adapt_pack.triangle(rows, keys)
            count += 1
            if count >= 2500:
                return count
    return count


def run(root, binary, case):
    spec = spec_for(case)
    x = hybrid.Ledger(case)
    rows = hybrid_search.seed(x)
    premise = (
        hybrid.ARCHIVE / "topology-native-port.XbBPZMJT/panel-private-qualified" / case
    )
    source = premise / "source.pb"
    masks, n = columns(source, spec)
    dest = root / case
    dest.mkdir()
    trace = []
    for iteration in range(7):
        total, masses, prices = hybrid_search.propose(x, rows)
        stats = {
            "iteration": iteration,
            "rows": len(rows),
            "price": str(total),
            "bound": ceil(total),
            "historical": int(spec["lower"]),
        }
        trace.append(stats)
        print(case, stats, flush=True)
        if iteration == 6:
            break
        size = len(rows)
        stats["triangles"] = induced(rows, masks, n, prices)
        if iteration:
            flow_bank.cuts(rows, prices, 101 + iteration)
        if len(rows) == size:
            break
    (dest / "trace.json").write_bytes(encode(trace))
    if ceil(total) < x.header["lower_bound"]:
        return
    proposal = adapt_pack.proposal(x, rows, masses, total)
    raw = (premise / "certify.stdout").read_text()
    proof = native_hybrid.attach(raw, proposal).encode()
    (dest / "proof.txt").write_bytes(proof)
    (dest / "source.pb").write_bytes(source.read_bytes())
    checked = flow_records.verify(
        root, binary, root, spec, case, sha(source.read_bytes()), sha(proof)
    )
    audit = response_proof.audit(dest / "source.pb", dest / "proof.txt")
    require(checked["lower"] == audit["lower"] == ceil(total), "mismatched endpoint")
    (dest / "checked.json").write_bytes(encode({"receipt": checked, "audit": audit}))


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("out", type=Path)
    cli.add_argument("binary", type=Path)
    cli.add_argument("--cases", nargs="+", default=CASES, choices=CASES)
    args = cli.parse_args()
    (args.out / "logs").mkdir(parents=True, exist_ok=True)
    for name in args.cases:
        run(args.out.resolve(), args.binary.resolve(), name)
