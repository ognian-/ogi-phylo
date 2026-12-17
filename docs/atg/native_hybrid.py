"""Attach untrusted row proposals to a structural receipt for native replay.

No new bound is established by this transcription. Use topology_verify on
the resulting version 5 frame with the original Source and optional witness.
"""

import argparse
import json
from fractions import Fraction
from math import ceil
from pathlib import Path


def unsigned(value):
    if type(value) is not int or not 0 <= value < 2**64:
        raise ValueError(f"expected unsigned integer, got {value!r}")
    return value


def proposals(terms):
    """Emit primitives before cuts and reuse each ordinal across all cuts.

    A q index is [zero_based_tip_ranks, [[one_based_site, factor], ...]].
    A p index is [one_based_site, weight_ids, singleton_sites, paths, masks].
    Path terminal zero is the reference. Omit masks with an empty list.
    Preserve the supplied order. Native replay validates the domain, prices
    the shared topology and charges the original site columns.
    """
    primitives = {}
    cuts = []

    def register(kind, index):
        pairs = ()
        if kind == "m":
            groups, index = index
            pairs = tuple(
                sorted(
                    (unsigned(i), unsigned(tip)) for i, tips in groups for tip in tips
                )
            )
        elif kind == "q":
            tips, sites = index
            index = len(tips)
            pairs = tuple((0, unsigned(t)) for t in tips) + tuple(
                (unsigned(s), unsigned(f)) for s, f in sites
            )
        elif kind == "p":
            index, weights, singletons, paths, masks = index
            pairs = (
                tuple((0, unsigned(i)) for i in weights)
                + tuple((1, unsigned(j)) for j in singletons)
                + tuple((unsigned(unsigned(u) + 2), unsigned(v)) for u, v in paths)
                + tuple((0, unsigned(m)) for m in masks)
            )
        elif kind not in ("w", "b", "c"):
            raise ValueError("expected a primitive inequality")
        key = kind, unsigned(index), pairs
        return primitives.setdefault(key, [len(primitives), 0, 1])

    for kind, index, n, d in terms:
        if not unsigned(n) or not unsigned(d):
            raise ValueError("expected a positive mass")
        if kind == "g":
            divisor, ingredients = index
            pairs = [(register(k, i)[0], unsigned(m)) for k, i, m in ingredients]
            cuts.append((kind, unsigned(divisor), pairs, n, d))
        else:
            entry = register(kind, index)
            if entry[1]:
                raise ValueError("repeated primitive selection")
            entry[1:] = n, d
    for (kind, index, pairs), (_, n, d) in primitives.items():
        yield kind, index, pairs, n, d
    yield from cuts


def attach(receipt, proof, prime=0, extra=Fraction(0), source="S"):
    objective = Fraction(proof["total"])
    if extra < 0 or prime not in (0, 2, 3, 5) or (not prime and extra):
        raise ValueError("choose a single supported prime for a residual claim")
    rows = []
    for ordinal, (kind, index, pairs, n, d) in enumerate(proposals(proof["terms"])):
        line = f"topology_certify_hybrid {source} ordinal={ordinal} kind={kind} index={index} n={n} d={d}"
        if pairs:
            line += " terms=" + ",".join(f"{i}:{v}" for i, v in pairs)
        rows.append(line + "\n")
    lines = receipt.splitlines(keepends=True)
    tag = f"topology_certify {source} "
    seal = f"topology_certify_end {source} "
    (begin,) = [i for i, line in enumerate(lines) if line.startswith(tag)]
    (end,) = [i for i, line in enumerate(lines) if line.startswith(seal)]
    h = dict(token.split("=", 1) for token in lines[begin][len(tag) :].split())
    if (
        begin >= end
        or h["proof_version"] not in ("2", "3")
        or h["lower_available"] != "1"
        or int(h["structural_rows"]) == 0
    ):
        raise ValueError("expected a sealed structural receipt")
    prior = int(h["lower_bound"])
    # The v3 domains are absent from v2, so make their empty counts explicit.
    h.setdefault("complement_components_rows", 0)
    h.setdefault("complement_component_rows", 0)
    h.setdefault("continuation_rows", 0)
    mixed = ceil(objective + extra)
    lower = max(mixed, prior)
    if h["upper_available"] == "1":
        gap = int(h["upper_bound"]) - lower
        if gap < 0:
            raise ValueError("proposed lower bound exceeds the witnessed total")
        h.update(
            gap=gap,
            globally_optimal=int(gap == 0),
            status="bounded" if gap else "optimal",
        )
    h.update(
        proof_version=5,
        lower_bound=lower,
        hybrid_prior=prior,
        hybrid_rows=len(rows),
        hybrid_prime=prime,
        hybrid_lower=mixed,
        hybrid_numerator=unsigned(objective.numerator),
        hybrid_denominator=unsigned(objective.denominator),
        hybrid_extra_numerator=unsigned(extra.numerator),
        hybrid_extra_denominator=unsigned(extra.denominator),
    )
    lines[begin] = tag + " ".join(f"{k}={v}" for k, v in h.items()) + "\n"
    lines[end:end] = rows
    return "".join(lines)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("receipt", type=Path)
    parser.add_argument("proposal", type=Path)
    parser.add_argument("case")
    parser.add_argument("output", type=Path)
    parser.add_argument("--source", default="S")
    parser.add_argument("--prime", type=int, default=0, choices=[0, 2, 3, 5])
    parser.add_argument("--extra", type=Fraction, default=Fraction(0))
    args = parser.parse_args()
    proof = json.loads(args.proposal.read_text())[args.case]
    result = attach(
        args.receipt.read_text(), proof, args.prime, args.extra, args.source
    )
    with args.output.open("x") as stream:
        stream.write(result)


if __name__ == "__main__":
    main()
