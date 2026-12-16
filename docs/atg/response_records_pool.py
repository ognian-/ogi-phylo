"""Reoptimize a frozen finite LP after one batch of shared-shape proposals.

The dual certificate bounds only this relaxation. Only topology_verify
receipts can update the global parsimony ledger.
"""

import argparse
import csv
import json
from fractions import Fraction as Q
from pathlib import Path

import flow_bank
import flow_bank_control
import flow_records as history
import flow_shape_check as oracle
import hybrid
import hybrid_refine as refine
import hybrid_search
import native_hybrid
from flow_records import read, require, sha
from response_records import HISTORY, encode, ingredients, prior, table

ROOT = hybrid.ARCHIVE
BANK = ROOT / history.NEW


def check_prices(graph, proposals, point):
    """Check all proposed debits using four-state Sankoff and Python integers."""
    obs, *_ = oracle.parse_tree(graph)
    labels = sorted(obs)
    changes = {name: dict(obs[name]) for name in labels}
    shapes = {}
    for proposal in proposals:
        ranks = tuple(proposal["ranks"])
        factors = tuple(map(tuple, proposal["factors"]))
        coeff = dict(factors)
        require(len(factors) == len(coeff) and min(coeff.values()) > 0, "sites")
        sites = list(coeff)
        ref = [b"ACGT".index(graph.reference[i - 1]) for i in sites]
        tips = [
            [
                changes[labels[t]].get(i, 1 << v).bit_length() - 1
                for i, v in zip(sites, ref, strict=True)
            ]
            for t in ranks
        ]
        costs = oracle.sankoff(tips, ref)
        baseline = [len(set(v)) - 1 for v in zip(*tips, ref, strict=True)]
        debit = int(((costs - baseline) @ list(coeff.values())).min())
        require(debit == proposal["rhs"] > 0, "shape debit")
        paid = sum(point.get(i, 0) * v for i, v in factors)
        require(debit > paid, "shape row already covered by frozen point")
        shapes["q", (ranks, factors)] = coeff, debit
    return shapes


def upper(ledger, rows, prices):
    """Repair a nonnegative vector, then check every inequality exactly."""
    point = {
        k: Q(float(v)).limit_denominator(10_000_000)
        for k, v in prices.items()
        if v > 1e-10
    }

    def deficit(a, h):
        return h - sum(c * point.get(k, 0) for k, c in a.items())

    # Fix occurrence-only rows first. Increasing any site afterwards can
    # only help, since every original site coefficient is nonnegative.
    for site in (False, True):
        for a, h in rows.values():
            if any(type(k) is int for k in a) != site:
                continue
            delta = deficit(a, h)
            if delta > 0:
                v = next(k for k in a if (type(k) is int) == site and a[k] > 0)
                point[v] = point.get(v, 0) + Q(delta, a[v])
    require(all(v >= 0 for v in point.values()), "negative dual")
    require(all(deficit(a, h) <= 0 for a, h in rows.values()), "infeasible dual")
    value = ledger.base + sum(v for k, v in point.items() if type(k) is int)
    return value, [[k, str(v)] for k, v in point.items()]


def run(spec, inputs, out, binary):
    name = spec["case"]
    path = out / name
    path.mkdir()
    control = name == "d1"
    pools = [BANK, BANK / "beam", BANK / "wide"]
    pools.extend([BANK / "all"] if control else [BANK / "deep", BANK / "final"])
    ledger, rows, _ = flow_bank.load(name, path, pools)
    for k in rows:
        if k[0] == "g":
            rows[k] = refine.cg(rows, *k[1])
    folder = BANK / ("control" if control else "cuts")
    old = json.loads((folder / f"{name}.0.json").read_text())[name]
    flow_bank_control.check(ledger, rows, old)
    point = {k: Q(n, d) for k, n, d in old["point"] if type(k) is int}
    before = len(rows)
    source, digest = prior.COLD[name]
    premise = ROOT / source
    literal = spec["lower_source_file_sha256"]
    (path / "source.pb").write_bytes(read(premise / "source.pb", literal))
    raw = (inputs / f"{name}.json").read_bytes()
    (path / "shapes.json").write_bytes(raw)
    proposals = json.loads(raw)
    rows.update(check_prices(oracle.native(path / "source.pb"), proposals, point))
    z, masses, prices = hybrid_search.propose(ledger, rows)
    top, dual = upper(ledger, rows, prices)
    require(top >= z and top >= Q(old["total"]), "inconsistent bounds")
    (path / "dual.json").write_bytes(encode({"total": str(top), "point": dual}))
    # No new cuts in this control. Historical cuts contain only old
    # ingredients and can be encoded by the ordinary C3 transcription.
    ordinary = {k: m for k, m in masses.items() if k[0] != "q"}
    subtotal = hybrid.exact(
        ledger.base, {k: (*rows[k], m) for k, m in ordinary.items()}
    )[0]
    proposal = hybrid_search.encode(ledger, rows, ordinary, subtotal)
    proposal["terms"].extend(
        [*k, m.numerator, m.denominator] for k, m in masses.items() if k[0] == "q"
    )
    proposal["total"] = str(z)
    (path / "proposal.json").write_bytes(encode({name: proposal}))
    original = read(premise / "certify.stdout", digest)
    proof = native_hybrid.attach(original.decode(), proposal).encode()
    (path / "proof.txt").write_bytes(proof)
    result = history.verify(out, binary, out, spec, name, literal, sha(proof))
    metadata = {
        "case": name,
        "rows_before": before,
        "proposals": len(proposals),
        "new_rows": len(rows) - before,
        "lp_before": old["total"],
        "packing": str(z),
        "dual": str(top),
        "dual_gap": str(top - z),
        "history": int(spec["lower"]),
        "verified": result["lower"],
        "increase": result["lower"] - int(spec["lower"]),
        **ingredients(path / "proof.txt"),
    }
    print(metadata, flush=True)
    return metadata, result


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("inputs", type=Path)
    parser.add_argument("out", type=Path)
    parser.add_argument("--binary", type=Path, required=True)
    args = parser.parse_args()
    args.out.mkdir(parents=True)
    (args.out / "logs").mkdir()
    binary = args.binary.resolve()
    pin = sha(binary.read_bytes())
    raw = read(Path(__file__).with_name("diverge_intervals.tsv"), HISTORY)
    specs = list(csv.DictReader(raw.decode().splitlines(), delimiter="\t"))
    results = [
        run(s, args.inputs, args.out, binary) for s in specs if s["case"] in prior.COLD
    ]
    table(args.out / "matrix.tsv", [v for v, r in results])
    table(args.out / "receipts.tsv", [r for v, r in results])
    read(binary, pin)
    files = {
        str(p.relative_to(args.out)): sha(p.read_bytes())
        for p in sorted(args.out.rglob("*"))
        if p.is_file()
    }
    (args.out / "run.json").write_bytes(encode({"binary": pin, "files": files}))


if __name__ == "__main__":
    main()
