"""Check disjoint center charges including cases with no ordinary triple nullity."""

import re
import sys
import tempfile
from fractions import Fraction
from pathlib import Path

from cycle_cli import projections
from repl import load_fixture, require
from shape_cli import attach, replay
from shell_replay import invoke


def words(patterns):
    return [
        bytes(ord("AC"[int(bit)]) for value in p for bit in f"{value:02b}")
        for p in patterns
    ]


def check(binary, folder, tips, supports, bonus, divisor=1):
    width = len(tips[0])
    leaves = {str(i): row for i, row in enumerate([*tips, tips[-1]])}
    load_fixture(folder / "source.pb", tips[0], leaves, [tuple(leaves)])
    raw, _ = invoke(
        binary, folder, "certify", "topology_certify(S,500000,67108864,10000)"
    )
    # The center has the highest ordinal.
    prior, b = projections(raw, supports[1], supports[2])
    c, a = b + 1, b + 2
    tail = f"topology_certify_weight_row S ordinal={a} count=2 kind=0 left=0 right=0 witness=0 numerator=1 denominator=1\n"
    for k, j in enumerate(supports[0]):
        tail += f"topology_certify_weight_site S row={a} ordinal={k} site={j} numerator=1 denominator=1\n"
    tag = "topology_certify_end S "
    prior = prior.replace(tag, tail + tag).replace(
        f" weight_rows={a} ", f" weight_rows={a + 1} "
    )
    terms = f" terms={a}:{b},{a}:{c}"

    def quote(r, d):
        obj = width + Fraction(3 + r, d)
        data = attach(prior, {"total": obj, "terms": [["w", b, 1, d]]})
        return data.replace(
            f" kind=w index={b} n=1 d={d}\n", f" kind=u index={r} n=1 d={d}{terms}\n"
        )

    if bonus == 0:
        replay(binary, folder, "intersect", quote(2, divisor), status="invalid")
        return
    data = quote(bonus, divisor)
    value = replay(binary, folder, "good", data)
    require(value["accepted"] and value["proof_version"] == 5, value)
    for i, bad in enumerate(
        [
            quote(bonus + 1, divisor + 1),
            quote(0, divisor),
            quote(1, divisor),
            data.replace(terms, ""),
            data.replace(terms, f" terms={a}:{b}"),
            data.replace(terms, f" terms={a}:{b},{b}:{c}"),
            data.replace(terms, f" terms={a}:{c},{a}:{b}"),
            data.replace(terms, f" terms={a}:{b},{a}:{b}"),
            data.replace(terms, f" terms={a}:{b},{a}:{a}"),
            data.replace(terms, f" terms={a}:{b},{a}:{a + 1}"),
            data.replace(terms, terms + f",{b}:{c}"),
            data.replace(
                f"row={a} ordinal=0 site=1 numerator=1",
                f"row={a} ordinal=0 site=1 numerator=2",
            ),
        ]
    ):
        require(data != bad, "unchanged mutation")
        replay(binary, folder, "bad" + str(i), bad, status="invalid")
    if divisor > 1:
        replay(binary, folder, "under", quote(bonus, divisor - 1), status="invalid")
    else:
        header = data.replace(" proof_version=5 ", " proof_version=6 ").replace(
            " hybrid_rows=1 ", " hybrid_rows=2 hybrid_nodes=1 "
        )
        header = re.sub(
            r" hybrid_(prime|numerator|denominator|extra_numerator|extra_denominator)=\d+",
            "",
            header,
        )
        header = header.replace(
            f" index={bonus} n=1 d=1 terms=", f" index={bonus} n=0 d=1 terms="
        )
        leaf = "topology_certify_hybrid S ordinal=1 kind=leaf d=1 terms=0:1\n"
        tree = header.replace(tag, leaf + tag)
        result = replay(binary, folder, "tree", tree)
        require(
            result["proof_version"] == 6 and result["lower_bound"] == width + 3 + bonus,
            result,
        )
        replay(
            binary,
            folder,
            "tree-deficit",
            tree.replace(f"kind=u index={bonus} ", f"kind=u index={bonus - 1} "),
            status="invalid",
        )
    replay(binary, folder, "limited", data, work=value["work"] - 1, status="unresolved")


if __name__ == "__main__":
    binary = Path(sys.argv[1]).resolve(strict=True)
    split = ((1, 2), (3, 4), (5, 6))
    # AB uses center labels 0,1. AC uses 2,3. Their ordinary three-way
    # incidence has nullity zero in the first case.
    disjoint = words(
        [
            (0, 0, 0),
            (0, 1, 2),
            (1, 0, 0),
            (1, 1, 0),
            (2, 2, 1),
            (2, 2, 3),
            (3, 2, 1),
            (3, 3, 3),
        ]
    )
    larger = words(
        [
            (0, 0, 0),
            (0, 1, 2),
            (0, 2, 0),
            (1, 0, 0),
            (1, 1, 0),
            (1, 2, 0),
            (2, 3, 1),
            (2, 3, 3),
            (3, 3, 1),
            (3, 3, 3),
        ]
    )
    # The first arm has two disconnected cycles and would consume the
    # whole center. Reversing the reservation order recovers one each.
    restricted = words(
        [
            (0, 0, 0),
            (0, 1, 1),
            (1, 0, 0),
            (1, 1, 1),
            (2, 2, 2),
            (2, 3, 2),
            (3, 2, 3),
            (3, 3, 3),
        ]
    )
    same = words([(0, 0, 0), (0, 1, 1), (1, 0, 0), (1, 1, 1), (2, 2, 2), (3, 3, 3)])
    overlap = [
        b"AAAA",
        b"AACA",
        b"ACAA",
        b"ACCA",
        b"AAAC",
        b"CACA",
        b"CACC",
        b"CCCA",
        b"CCCC",
        b"CAAA",
    ]
    for tips, supports, premium, d in [
        (disjoint, split, 2, 1),
        (larger, split, 3, 1),
        (restricted, split, 2, 1),
        (same, split, 0, 1),
        (overlap, ((1, 2), (1, 3), (1, 4)), 2, 3),
    ]:
        with tempfile.TemporaryDirectory() as name:
            check(binary, Path(name), tips, supports, premium, d)
