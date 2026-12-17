"""Fresh-process replay of two projected supports with a shared topology."""

import re
import sys
import tempfile
from fractions import Fraction
from itertools import product
from pathlib import Path

from repl import load_fixture, receipt, require
from shape_cli import attach, replay
from shell_replay import invoke


def projections(raw, left, right):
    h, _ = receipt(raw)
    n = h["weight_rows"]
    require(n and h["structural_rows"], h)
    # The old selection stays valid. Discard its optional optimality witness,
    # whose domain did not include either new projection.
    lines = [
        line
        for line in raw.splitlines()
        if not line.startswith("topology_certify_weight_dual ")
    ]
    i = next(
        i for i, row in enumerate(lines) if row.startswith("topology_certify_end S ")
    )
    terms = []
    for j, support in enumerate([left, right], n):
        terms.append(
            f"topology_certify_weight_row S ordinal={j} count=2 kind=0 left=0 right=0 witness=0 numerator=1 denominator=1"
        )
        for k, site in enumerate(support):
            terms.append(
                f"topology_certify_weight_site S row={j} ordinal={k} site={site} numerator=1 denominator=1"
            )
    lines[i:i] = terms
    prior = ("\n".join(lines) + "\n").replace(
        f" weight_rows={n} ", f" weight_rows={n + 2} "
    )
    prior = re.sub(
        r"(weight_dual_rows|weighted_optimal|weighted_dual_numerator)=\d+",
        r"\g<1>=0",
        prior,
    )
    return prior, n


def check(binary, folder, width):
    # All words. On four sites the graph is K4,4. On three sites it is
    # two disjoint K2,2 graphs, one for each state of the shared site.
    # Duplicating a named observation and the reference must not add edges.
    words = [bytes(t) for t in product(b"AC", repeat=width)]
    leaves = {str(i): row for i, row in enumerate([*words, words[-1]])}
    load_fixture(folder / "source.pb", words[0], leaves, [tuple(leaves)])
    raw, _ = invoke(
        binary, folder, "certify", "topology_certify(S,50000,67108864,10000)"
    )
    prior, left = projections(raw, [1, 2], [width - 1, width])
    right = left + 1
    bonus = 9 if width == 4 else 2
    divisor = 1 if width == 4 else 2

    def proof(bonus, divisor):
        total = width + Fraction(2 + bonus, divisor)
        data = attach(prior, {"total": total, "terms": [["w", left, 1, divisor]]})
        return data.replace(
            f" kind=w index={left} n=1 d={divisor}\n",
            f" kind=r index={bonus} n=1 d={divisor} terms={left}:{right}\n",
        )

    data = proof(bonus, divisor)
    value = replay(binary, folder, "good", data)
    require(value["accepted"] and value["proof_version"] == 5, value)
    pair = f" terms={left}:{right}"
    for i, bad in enumerate(
        [
            proof(bonus + 1, divisor),
            proof(0, divisor),
            data.replace(pair, f" terms={left}:{left}"),
            data.replace(pair, f" terms={right}:{left}"),
            data.replace(pair, f" terms={left}:{right + 1}"),
            data.replace(pair, pair + f",{left}:{right}"),
            data.replace(pair, ""),
            data.replace(
                f"row={right} ordinal=0 site={width - 1} numerator=1",
                f"row={right} ordinal=0 site={width - 1} numerator=2",
            ),
        ]
    ):
        require(data != bad, "unchanged mutation")
        replay(binary, folder, "bad" + str(i), bad, status="invalid")
    if width == 3:
        # A false union-of-sites implementation would accept this mass.
        replay(binary, folder, "double", proof(bonus, 1), status="invalid")
    else:
        # A one-leaf version 6 proof excludes site excess at most ten.
        header = data.replace(" proof_version=5 ", " proof_version=6 ")
        header = header.replace(" hybrid_rows=1 ", " hybrid_rows=2 hybrid_nodes=1 ")
        header = re.sub(
            r" hybrid_(prime|numerator|denominator|extra_numerator|extra_denominator)=\d+",
            "",
            header,
        )
        header = header.replace(" index=9 n=1 d=1 terms=", " index=9 n=0 d=1 terms=")
        leaf = "topology_certify_hybrid S ordinal=1 kind=leaf d=1 terms=0:1\n"
        tree = header.replace(
            "topology_certify_end S ", leaf + "topology_certify_end S "
        )
        result = replay(binary, folder, "tree", tree)
        require(result["proof_version"] == 6 and result["lower_bound"] == 15, result)
        replay(
            binary,
            folder,
            "tree-deficit",
            tree.replace("kind=r index=9 ", "kind=r index=8 "),
            status="invalid",
        )
    replay(binary, folder, "limited", data, work=1, status="unresolved")


if __name__ == "__main__":
    binary = Path(sys.argv[1]).resolve(strict=True)
    for width in (3, 4):
        with tempfile.TemporaryDirectory() as owner:
            check(binary, Path(owner), width)
