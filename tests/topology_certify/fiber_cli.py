"""Check incompatible splits of one repeated center label."""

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
        obj = width + Fraction((3 + r) if r <= 2 else (7 + 2 * r), d)
        data = attach(prior, {"total": obj, "terms": [["w", b, 1, d]]})
        return data.replace(
            f" kind=w index={b} n=1 d={d}\n", f" kind=f index={r} n=1 d={d}{terms}\n"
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
            result["proof_version"] == 6
            and result["lower_bound"] == value["lower_bound"],
            result,
        )
        replay(
            binary,
            folder,
            "tree-deficit",
            tree.replace(f"kind=f index={bonus} ", f"kind=f index={bonus - 1} "),
            status="invalid",
        )
    replay(binary, folder, "limited", data, work=value["work"] - 1, status="unresolved")


if __name__ == "__main__":
    binary = Path(sys.argv[1]).resolve(strict=True)
    split = ((1, 2), (3, 4), (5, 6))
    # All three pass through overlapping cycle sets. The first ordinary
    # triple has nullity zero. A second and third need unequal prices.
    two = words(
        [
            (1, 1, 2),
            (0, 2, 2),
            (0, 0, 3),
            (1, 2, 0),
            (3, 2, 1),
            (2, 3, 1),
            (2, 1, 0),
            (3, 1, 0),
            (3, 1, 1),
        ]
    )
    three = words(
        [
            (3, 2, 1),
            (2, 0, 2),
            (1, 1, 0),
            (0, 3, 1),
            (2, 2, 1),
            (0, 3, 2),
            (2, 1, 2),
            (0, 0, 2),
            (2, 1, 0),
            (1, 1, 3),
            (1, 1, 1),
            (1, 0, 0),
        ]
    )
    four = words(
        [
            (0, 1, 3),
            (1, 2, 3),
            (3, 0, 0),
            (0, 0, 3),
            (2, 2, 3),
            (2, 1, 3),
            (1, 3, 2),
            (3, 3, 3),
            (0, 2, 1),
            (0, 2, 3),
            (2, 2, 1),
            (2, 3, 3),
        ]
    )
    same = words([(0, 0, 0), (0, 1, 1), (1, 0, 0), (1, 1, 1), (2, 2, 2), (3, 3, 3)])
    for tips, premium, d in [(two, 2, 1), (three, 3, 3), (four, 4, 3), (same, 0, 1)]:
        with tempfile.TemporaryDirectory() as name:
            check(binary, Path(name), tips, split, premium, d)
