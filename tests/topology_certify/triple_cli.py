"""Fresh verifier checks on full binary products and repeated projected sites."""

import re
import sys
import tempfile
from fractions import Fraction
from itertools import product
from pathlib import Path

from cycle_cli import projections
from repl import load_fixture, require
from shape_cli import attach, replay
from shell_replay import invoke


def check(binary, folder, supports, bonus, divisor):
    width = max(map(max, supports))
    words = [bytes(t) for t in product(b"AC", repeat=width)]
    # Include the reference and another word twice. Equal tuples must not
    # increase the debit. The UA added by the verifier is also the first word.
    leaves = {str(i): row for i, row in enumerate([*words, words[-1]])}
    load_fixture(folder / "source.pb", words[0], leaves, [tuple(leaves)])
    raw, _ = invoke(
        binary, folder, "certify", "topology_certify(S,500000,67108864,10000)"
    )
    prior, a = projections(raw, *supports[:2])
    b, c = a + 1, a + 2
    tail = f"topology_certify_weight_row S ordinal={c} count=2 kind=0 left=0 right=0 witness=0 numerator=1 denominator=1\n"
    for k, j in enumerate(supports[2]):
        tail += f"topology_certify_weight_site S row={c} ordinal={k} site={j} numerator=1 denominator=1\n"
    tag = "topology_certify_end S "
    prior = prior.replace(tag, tail + tag).replace(
        f" weight_rows={c} ", f" weight_rows={c + 1} "
    )
    terms = f" terms={a}:{b},{a}:{c}"

    def price(extra, d):
        amount = width + Fraction(3 + extra, d)
        data = attach(prior, {"total": amount, "terms": [["w", a, 1, d]]})
        return data.replace(
            f" kind=w index={a} n=1 d={d}\n",
            f" kind=t index={extra} n=1 d={d}{terms}\n",
        )

    data = price(bonus, divisor)
    value = replay(binary, folder, "good", data)
    require(value["accepted"] and value["proof_version"] == 5, value)
    for i, bad in enumerate(
        [
            price(bonus + 1, divisor),
            price(0, divisor),
            data.replace(terms, ""),
            data.replace(terms, f" terms={a}:{b}"),
            data.replace(terms, f" terms={a}:{b},{b}:{c}"),
            data.replace(terms, f" terms={a}:{c},{a}:{b}"),
            data.replace(terms, f" terms={a}:{b},{a}:{b}"),
            data.replace(terms, f" terms={a}:{b},{a}:{c + 1}"),
            data.replace(terms, terms + f",{b}:{c}"),
            data.replace(
                f"row={c} ordinal=0 site={supports[2][0]} numerator=1",
                f"row={c} ordinal=0 site={supports[2][0]} numerator=2",
            ),
        ]
    ):
        require(data != bad, "unchanged mutation")
        replay(binary, folder, "bad" + str(i), bad, status="invalid")
    if divisor > 1:
        replay(
            binary, folder, "undercharge", price(bonus, divisor - 1), status="invalid"
        )
    if divisor == 1:
        header = data.replace(" proof_version=5 ", " proof_version=6 ")
        header = header.replace(" hybrid_rows=1 ", " hybrid_rows=2 hybrid_nodes=1 ")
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
        require(result["proof_version"] == 6 and result["lower_bound"] == 63, result)
        replay(
            binary,
            folder,
            "tree-deficit",
            tree.replace(f"kind=t index={bonus} ", f"kind=t index={bonus - 1} "),
            status="invalid",
        )
    replay(binary, folder, "limited", data, work=value["work"] - 1, status="unresolved")


if __name__ == "__main__":
    binary = Path(sys.argv[1]).resolve(strict=True)
    # The 4 x 4 x 4 product has rank 4+4+4-2. Both overlaps have
    # eight independent columns (constant, four singletons, three pairs).
    for supports, bonus, divisor in [
        (((1, 2), (3, 4), (5, 6)), 54, 1),
        (((1, 2), (2, 3), (3, 4)), 8, 2),
        (((1, 2), (1, 3), (1, 4)), 8, 3),
    ]:
        with tempfile.TemporaryDirectory() as owner:
            check(binary, Path(owner), supports, bonus, divisor)
