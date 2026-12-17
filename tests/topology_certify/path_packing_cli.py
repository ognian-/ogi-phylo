"""Replay packed paths with and without support-specific dependencies."""

import re
import sys
import tempfile
from fractions import Fraction
from pathlib import Path

from hidden_cli import premise
from repl import load_fixture, require
from shape_cli import attach, replay
from shell_replay import invoke


def check(binary, folder):
    # The first two sites realize all four binary pairs. The last site
    # changes between two occurrences of each word. Terminal 0 is UA.
    tips = [bytes(b"AC"[(i >> j) & 1] for j in range(3)) for i in range(8)]
    leaves = {str(i): row for i, row in enumerate(tips)}
    load_fixture(folder / "source.pb", tips[0], leaves, [tuple(leaves)])
    raw, _ = invoke(
        binary, folder, "certify", "topology_certify(S,500000,67108864,10000)"
    )
    prior, index = premise(raw, 2, 1)
    paths = [(0, 5), (2, 6), (3, 7), (4, 8)]

    def quote(weights, singles, masks, rhs, den):
        terms = [3, weights, singles, paths, masks]
        return attach(
            prior, {"total": 3 + Fraction(rhs, den), "terms": [["p", terms, 1, den]]}
        )

    # At zero slack of the 2-site premise, all four disjoint paths
    # consume a change at site 3. Thus 3*x1 + 3*x2 + x3 >= 6.
    plain = quote([index], [], [], 6, 3)
    ok = replay(binary, folder, "projection", plain)
    require(ok["proof_version"] == 5 and ok["lower_bound"] >= 5, ok)
    replay(binary, folder, "limit", plain, work=ok["work"] - 1, status="unresolved")
    replay(binary, folder, "projection-mask", quote([index], [], [7], 6, 3))

    # For singletons mark paths 0,2 on site 1 and 0,1 on site 2.
    # Every pair still has a separator. Each premise costs only two.
    masked = quote([], [1, 2], [5, 3], 3, 2)
    replay(binary, folder, "singletons", masked)
    raw_terms = "1:1,1:2,2:5,4:6,5:7,6:8,0:5,0:3"
    require(raw_terms in masked, "encoding")
    invalid = [
        quote([index + 1], [], [], 6, 3),
        quote([index], [], [3], 6, 3),  # unprotected pair
        quote([index], [], [], 6, 2),  # capacity overrun
        quote([index], [], [], 7, 3),  # incorrect charge
        quote([index], [], [0], 6, 3),
        quote([index], [], [16], 6, 3),
        plain.replace(
            f"row={index} ordinal=0 site=1 numerator=1",
            f"row={index} ordinal=0 site=1 numerator=2",
        ),
        masked.replace("kind=p index=3", "kind=p index=0"),
        masked.replace("kind=p index=3", "kind=p index=1"),
    ]
    for before, after in (
        ("1:1,1:2,", ""),  # no supports
        ("1:1,1:2,", "1:2,1:1,"),
        ("1:1,1:2,", "1:1,1:1,"),
        ("1:2,", "1:4,"),
        ("2:5", "2:4"),  # constant endpoints
        ("2:5", "2:9"),
        ("2:5", "18446744073709551615:5"),
        ("2:5", "2:6"),  # repeated endpoint
        ("2:5,4:6", "2:6,4:5"),  # both paths must cross the same cut
        ("0:5,0:3", "0:1,0:3"),
        ("0:5,0:3", "0:5"),
        ("0:5,0:3", "1:5,0:3"),
        (raw_terms, "1:1,1:2"),
    ):
        invalid.append(masked.replace(raw_terms, raw_terms.replace(before, after)))
    for i, bad in enumerate(invalid):
        require(bad not in (masked, plain), "no mutation")
        replay(binary, folder, f"invalid-{i}", bad, status="invalid")

    # Use the path row as the sole paying premise of a v6 integer leaf.
    tree = masked.replace(" proof_version=5 ", " proof_version=6 ").replace(
        " hybrid_rows=1 ", " hybrid_rows=2 hybrid_nodes=1 "
    )
    tree = re.sub(
        r" hybrid_(prime|numerator|denominator|extra_numerator|extra_denominator)=\d+",
        "",
        tree,
    )
    tag = "topology_certify_end S "
    tree = tree.replace(" n=1 d=2 terms=", " n=0 d=1 terms=").replace(
        tag, "topology_certify_hybrid S ordinal=1 kind=leaf d=2 terms=0:1\n" + tag
    )
    checked = replay(binary, folder, "leaf", tree)
    require(checked["proof_version"] == 6 and checked["lower_bound"] >= 5, checked)
    replay(
        binary,
        folder,
        "unpaid",
        tree.replace("kind=leaf d=2", "kind=leaf d=3"),
        status="invalid",
    )


if __name__ == "__main__":
    with tempfile.TemporaryDirectory() as work:
        check(Path(sys.argv[1]).resolve(strict=True), Path(work))
