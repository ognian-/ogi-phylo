"""Fresh-process replay for zero- and one-hidden projections."""

import re
import sys
import tempfile
from fractions import Fraction
from pathlib import Path

from repl import load_fixture, receipt, require
from shape_cli import attach, replay
from shell_replay import invoke


def premise(raw, width, debit):
    header, _ = receipt(raw)
    n = header["weight_rows"]
    require(n and header["structural_rows"], header)
    lines = [
        line
        for line in raw.splitlines()
        if not line.startswith("topology_certify_weight_dual ")
    ]
    end = next(
        i for i, row in enumerate(lines) if row.startswith("topology_certify_end S ")
    )
    extra = [
        f"topology_certify_weight_row S ordinal={n} count={width} kind=0 left=0 right=0 witness=0 numerator={debit} denominator=1"
    ]
    extra += [
        f"topology_certify_weight_site S row={n} ordinal={j} site={j + 1} numerator=1 denominator=1"
        for j in range(width)
    ]
    lines[end:end] = extra
    text = ("\n".join(lines) + "\n").replace(
        f" weight_rows={n} ", f" weight_rows={n + 1} "
    )
    return re.sub(
        r"(weight_dual_rows|weighted_optimal|weighted_dual_numerator)=\d+",
        r"\g<1>=0",
        text,
    ), n


def check(binary, folder, h):
    # For h=1 the four possible added words give primary excesses
    # (2,1,2,1) and secondary excesses (0,1,0,1). The minimum of the
    # sum is two, although the sum of the two minima is only one.
    width = 4 if h else 3
    states = [0, 1, 2, 5, 10, 12] if h else list(range(8))
    tips = [bytes(ord("AC"[(u >> j) & 1]) for j in range(width)) for u in states]
    if h:
        tips = [u + v for u in tips for v in (b"AA", b"AC", b"CA", b"CC")]
    leaves = {str(i): row for i, row in enumerate([*tips, tips[-1]])}
    load_fixture(folder / "source.pb", tips[0], leaves, [tuple(leaves)])
    raw, _ = invoke(
        binary, folder, "certify", "topology_certify(S,500000,67108864,10000)"
    )
    debit = len(states) - 1 + h - width
    prior, r = premise(raw, width, debit)
    bonus = 1 + h
    terms = [1, 3, 3, 4] if h else [1, 2]
    d = bonus + 1 + h

    def pairs(ids):
        return " terms=" + ",".join(f"{r}:{s}" for s in ids)

    def quote(k, den, selector):
        obj = len(tips[0]) + Fraction(k * (debit + 1), den)
        out = attach(prior, {"total": obj, "terms": [["w", r, 1, den]]})
        return out.replace(
            f" kind=w index={r} n=1 d={den}\n",
            f" kind=h index={k} n=1 d={den}" + pairs(selector) + "\n",
        )

    good = quote(bonus, d, terms)
    ok = replay(binary, folder, "good", good)
    require(ok["accepted"] and ok["proof_version"] == 5, ok)
    field = pairs(terms)
    bad = [
        quote(bonus + 1, d + 1, terms),
        quote(bonus, d - 1, terms),
        quote(0, d, terms),
        good.replace(field, ""),
        good.replace(field, pairs([1])),
        good.replace(field, pairs([0, *terms])),
        good.replace(field, pairs([*terms, width + 1])),
        good.replace(field, pairs(terms[::-1])),
        good.replace(field, pairs([1, 1, *terms])),
        good.replace(field, field.replace(f"{r}:1", f"{r + 1}:1", 1)),
        good.replace(
            f"row={r} ordinal=0 site=1 numerator=1",
            f"row={r} ordinal=0 site=1 numerator=2",
        ),
    ]
    if h:
        bad.append(good.replace(field, pairs([1, 3, 4])))
    for i, item in enumerate(bad):
        require(item != good, "unchanged mutation")
        replay(binary, folder, "bad" + str(i), item, status="invalid")
    if h:
        header = good.replace(" proof_version=5 ", " proof_version=6 ").replace(
            " hybrid_rows=1 ", " hybrid_rows=2 hybrid_nodes=1 "
        )
        header = re.sub(
            r" hybrid_(prime|numerator|denominator|extra_numerator|extra_denominator)=\d+",
            "",
            header,
        )
        header = header.replace(
            f" index={bonus} n=1 d={d} terms=", f" index={bonus} n=0 d=1 terms="
        )
        tag = "topology_certify_end S "
        leaf = f"topology_certify_hybrid S ordinal=1 kind=leaf d={d} terms=0:1\n"
        tree = header.replace(tag, leaf + tag)
        checked = replay(binary, folder, "tree", tree)
        require(checked["proof_version"] == 6 and checked["lower_bound"] >= 8, checked)
        replay(
            binary,
            folder,
            "deficit",
            tree.replace(field, pairs([1, 3, 4])),
            status="invalid",
        )
    replay(binary, folder, "limit", good, work=ok["work"] - 1, status="unresolved")


if __name__ == "__main__":
    executable = Path(sys.argv[1]).resolve(strict=True)
    for h in (0, 1):
        with tempfile.TemporaryDirectory() as work:
            check(executable, Path(work), h)
