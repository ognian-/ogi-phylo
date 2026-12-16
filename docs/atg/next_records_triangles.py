"""Measure the exact marginal debit of rounded triangles at fixed masses.

The held recipe changes only by replacing each triangle with its three
half-weight edges. This keeps every site load unchanged. Dropping every q
payment and q-only cut instead can only free capacity. The outputs are
counterfactual arithmetic, never fresh global certificates.
"""

import argparse
import csv
from fractions import Fraction as Q
from math import ceil
from pathlib import Path

from next_records import prior, read, require, table


def prices(lines, debits):
    factors = {}
    direct = Q(0)
    mass = Q(0)
    cuts = 0
    for line in lines:
        if not line.startswith("topology_certify_hybrid S "):
            continue
        r = dict(x.split("=", 1) for x in line.split()[2:])
        if r["kind"] not in ("q", "g"):
            continue
        terms = [tuple(map(int, t.split(":"))) for t in r["terms"].split(",")]
        value = Q(int(r["n"]), int(r["d"]))
        index = int(r["index"])
        if r["kind"] == "q":
            i = int(r["ordinal"])
            factors[i] = terms[index:]
            direct += value * debits[i]
        elif any(k in factors for k, _ in terms):
            require(
                index == 2
                and len(terms) == 3
                and all(m == 1 and k in factors and debits[k] == 1 for k, m in terms),
                "mixed cut",
            )
            vertices = {site for k, _ in terms for site, _ in factors[k]}
            edges = {tuple(s for s, _ in factors[k]) for k, _ in terms}
            require(
                len(vertices) == 3
                and len(edges) == 3
                and all(len(e) == 2 for e in edges)
                and all(v == 1 for k, _ in terms for _, v in factors[k]),
                "nontriangle",
            )
            cuts += 1
            mass += value
    require(debits.keys() == factors.keys(), "mismatched q rows")
    return direct, cuts, mass


def measure(study):
    with (study / "grade/arithmetic.tsv").open() as stream:
        audit = list(csv.DictReader(stream, delimiter="\t"))
    with (study / "grade/trials.tsv").open() as stream:
        trials = list(csv.DictReader(stream, delimiter="\t"))
    for name in prior.COLD:
        tag = f"cold/conflicts/{name}"
        (row,) = [r for r in audit if r["owner"].endswith("/" + tag)]
        (trial,) = [r for r in trials if r["verified_owner"] == row["owner"]]
        debit = {
            i: h
            for i, _, _, h, _ in (
                map(int, t.split("/")) for t in row["q_details"].split(",") if t
            )
        }
        total = Q(row["total"])
        require(
            Q(row["extra"]) == 0 and ceil(total) == int(row["lower"]), "nonzero repair"
        )
        raw = read(study / tag / "proof.txt", trial["proof_sha256"])
        direct, cuts, mass = prices(raw.decode().splitlines(), debit)
        require(cuts == int(row["q_cuts"]), "missing cuts")
        prior_floor = int(trial["prior"])
        yield {
            "case": name,
            "published": row["lower"],
            "prior": prior_floor,
            "packing": str(total),
            "paid_shapes": row["paid_q"],
            "triangle_cuts": cuts,
            "direct_debit": str(direct),
            "triangle_debit": str(2 * mass),
            "rounding_gain": str(mass / 2),
            "half_edges": max(prior_floor, ceil(total - mass / 2)),
            "omit_q": max(prior_floor, ceil(total - direct - 2 * mass)),
        }


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("study", type=Path)
    cli.add_argument("out", type=Path)
    args = cli.parse_args()
    table(args.out, list(measure(args.study)))
