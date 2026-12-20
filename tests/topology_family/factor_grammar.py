#!/usr/bin/env python3
"""Check factoring of arbitrary named grammars independently of optimality.

Run python3 -B tests/topology_family/factor_grammar.py LARCH3 NEW_WORK_DIR.
"""

import json
import random
import sys
from collections import Counter
from functools import cache
from hashlib import sha256
from itertools import chain, combinations, product
from pathlib import Path

from grammar import Family, Writer, panel_source, paired
from optimal import clades, invoke, trees


def language(text, names, pins):
    """Expand small trees exactly. For wide examples retain disjoint hierarchies.

    Selecting each CHOICE leaves a hierarchy whose binary resolutions are
    unrestricted. Internal masks suffice to describe the entire hierarchy.
    """
    n = len(names)
    header, *lines = text.splitlines()
    assert header == "\t".join(("L3G1", str(n), *pins, "0"))
    masks, groups, used = [], [], set()
    for i, line in enumerate(lines):
        idx, op, label, args = line.split("\t")
        mask = int(label, 16)
        assert idx == str(i) and mask > 0 and label == f"{mask:x}", line
        if i < n:
            assert op == "leaf" and args == "-" and mask == 1 << i, line
            row = [frozenset()]
        else:
            ids = tuple(map(int, args.split(",")))
            assert len(ids) >= 2 and all(0 <= j < i for j in ids)
            used.update(ids)
            parts = [masks[j] for j in ids]
            if op == "choice":
                assert set(parts) == {mask}, line
                row = list(chain.from_iterable(groups[j] for j in ids))
            else:
                assert op == ("join" if len(ids) == 2 else "refine"), line
                assert sum(parts) == mask and sum(m.bit_count() for m in parts) == mask.bit_count()
                shapes = [{mask}]
                if n <= 9 and op == "refine":
                    # The nine-tip controls contain just three-tip refinements.
                    assert len(ids) <= 7
                    shapes = [{sum(m for j, m in enumerate(parts) if k >> j & 1)
                               for k in clades(tree)[1]} for tree in trees(len(ids))]
                row = [frozenset().union(*terms) for terms in product(shapes, *(groups[j] for j in ids))]
        assert len(row) == len(set(row)), line
        groups.append(row)
        masks.append(mask)
    assert used == set(range(len(lines) - 1)) and masks[-1] == (1 << n) - 1
    proper = [group - {masks[-1]} for group in groups[-1]]
    if n <= 9:
        assert all(len(group) == n - 2 for group in proper)
        return Family(names, pins, 0, keys={tuple(sorted(group)) for group in proper})
    # Family checks pairwise incompatibility of every pair of hierarchies.
    return Family(names, pins, 0, groups=proper)


def equivalent(a, b):
    assert (a.total, a.common) == (b.total, b.common)
    if a.keys is not None:
        assert a.keys == b.keys
    else:
        # Each pairwise intersection is the set of binary resolutions of
        # the union of the two requirements. Disjointness prevents repeats.
        assert sum(a.count(group) for group in b.groups) == a.total


def explicit(w, rows):
    """Preserve correlations by listing whole binary trees at the root."""
    @cache
    def emit(tree):
        if isinstance(tree, int):
            return tree
        return w.add("join", emit(tree[0]), emit(tree[1]))

    w.add("choice", *map(emit, rows))


def complete(w, n):
    """A shared DAG containing every unordered binary split of every subset."""
    @cache
    def build(mask):
        if mask.bit_count() == 1:
            return mask.bit_length() - 1
        left = (mask - 1) & mask
        ways = []
        while left:
            if left & (mask & -mask):
                ways.append(w.add("join", build(left), build(mask ^ left)))
            left = (left - 1) & mask
        return w.add("choice", *ways) if len(ways) > 1 else ways[0]

    build((1 << n) - 1)


def parity(w, n, residue, shared):
    """Every pair of three-way choices is feasible. A triple can still fail."""
    units = list(range(9)) if n == 9 else [w.add("refine", *range(i, n, 9)) for i in range(9)]

    def axis(start, i):
        part = units[start:start + 3]
        return w.add("join", part[i], w.add("join", part[i - 1], part[i - 2]))

    if shared:
        axis = cache(axis)
    options = [w.add("refine", axis(0, i), axis(3, j), axis(6, (residue - i - j) % 3))
               for i, j in product(range(3), repeat=2)]
    w.add("choice", *options)


def generate(label, n, pins):
    w = Writer(n, pins)
    if label == "pair":
        w.add("join", 1, 0)
    elif label.startswith("all-"):
        complete(w, n)
    elif label == "five-of-nine":
        # At one three-way region only the cherry 6 admits a free choice
        # at the other. The remaining two resolutions require clade 15.
        explicit(w, (t for t in trees(n) if 7 in (k := clades(t)[1]) and (6 in k or 15 in k)))
    elif label.startswith("cover-"):
        # Two crossing cherries, with all residual resolutions admitted.
        explicit(w, (t for t in trees(n) if set(clades(t)[1]) & {3, 5}))
    elif label == "unequal":
        explicit(w, (t for t in trees(n) if set(clades(t)[1]) & {3, 13}))
    elif label == "missing-one":
        explicit(w, trees(n)[1:])
    elif label == "paired":
        return paired(pins, False)
    elif label == "implicit":
        # Clade 3 is explicit on just one side. On the other side it can
        # arise implicitly in a free refinement of 0,1,2.
        a = w.add("join", w.add("refine", 0, 1, 2), w.add("refine", 3, 4, 5))
        b = w.add("join", w.add("join", w.add("join", 0, 1), 3), w.add("refine", 2, 4, 5))
        w.add("choice", a, b)
    elif label.startswith("random-"):
        rng = random.Random(37 + int(label.split("-")[1]))
        explicit(w, rng.sample(trees(n), rng.randrange(3, 32)))
    elif "parity" in label:
        parity(w, n, int(label[-1]), "expanded" not in label)
    elif label == "wide-cover":
        a = w.add("refine", w.add("join", 0, 126), *range(1, 126))
        b = w.add("refine", w.add("join", 125, 126), *range(125))
        w.add("choice", a, b)
    elif label == "two-huge":
        # All discriminatory masks lie entirely in the high word. The
        # subtrees multiply the two branch counts far beyond 128 bits.
        a = w.add("refine", *range(62))
        b = w.add("refine", *range(62, 124))
        x = w.add("refine", a, b, w.add("join", 124, 125), 126)
        y = w.add("refine", b, a, w.add("join", 124, 126), 125)
        w.add("choice", x, y)
    elif label.startswith("nested-"):
        a = w.add("refine", *range(20))
        b = w.add("refine", *range(n - 23, n))
        center = w.add("refine", a, b, *range(20, 27))
        w.add("refine", center, *range(27, n - 23))
    else:
        assert label.startswith("free-")
        w.add("refine", *range(n))
    return w.text()


def cases():
    yield "pair", 2
    yield "five-of-nine", 5
    yield "missing-one", 5
    yield "unequal", 6
    yield "paired", 8
    yield "implicit", 6
    for n in (5, 6):
        yield f"all-{n}", n
        yield f"cover-{n}", n
    for i in range(18):
        yield f"random-{i}", 5 + i % 3
    for n in (64, 65, 127):
        yield f"free-{n}", n
        yield f"nested-{n}", n
    yield "two-huge", 127
    yield "wide-cover", 127
    yield "expanded-parity-0", 9
    yield "wide-expanded-parity-0", 127
    for i in range(2):
        yield f"parity-{i}", 9
        yield f"wide-parity-{i}", 127


def size(text):
    lines = text.splitlines()[1:]
    return len(lines), sum(line.count(",") + 1 for line in lines if not line.endswith("-"))


def check_report(program, source, out, original):
    result = json.loads((out / "RESULT.json").read_bytes())
    meta = json.loads((out / "grammar.json").read_bytes())
    assert result["complete"] is True and result["global_coverage"] is False
    assert result["scope"] == "displayed_named_rooted_binary"
    assert result["grammar_sha256"] == sha256(program.read_bytes()).hexdigest()
    assert meta["global_coverage"] is False and meta["mask_order"] == original.names
    assert result["declared_score"] == meta["score"] == original.score
    for row in (meta, result):
        assert row["source_sha256"] == sha256(source.read_bytes()).hexdigest()
        assert (row["reference_sha256"], row["observations_sha256"]) == original.pins
    assert meta["distinct_topologies"] == result["represented_trees"] == str(original.total)
    assert meta["universal_clades"] == len(original.common)
    assert meta["consensus_refinements"] == str(original.consensus)
    before, after = program.read_text(), (out / "grammar.tsv").read_text()
    stats = result["factor"]
    assert size(before) == (stats["input_nodes"], stats["input_edges"])
    assert size(after) == (stats["nodes"], stats["edges"]) == (meta["nodes"], meta["edges"])
    assert sum(size(after)) <= sum(size(before))
    if stats["fallback"]:
        assert after == before and not stats["covers"] and not stats["splits"]
    full = (1 << original.n) - 1
    units = original.common | {1 << i for i in range(original.n)}
    arities = Counter(min(b for b in original.common | {full} if b != a and a & b == a) for a in units)
    assert stats["max_arity"] == max(arities.values())
    return stats


def run(tool, work):
    work.mkdir(parents=True)
    inputs, fixtures, originals = {}, {}, {}
    for label, n in cases():
        source = work / f"tips-{n}.pb"
        if n not in inputs:
            inputs[n] = panel_source(source, n)
        names, pins = inputs[n]
        program = work / f"{label}.tsv"
        program.write_text(generate(label, n, pins))
        original = language(program.read_text(), names, pins)
        originals[label] = original
        out = work / label
        args = ["--source", source, "--grammar", program]
        fixtures[label] = args
        invoke(tool, "factor-grammar", *args, "--out", out)
        invoke(tool, "verify-factor", *args, "--result", out)
        text = (out / "grammar.tsv").read_text()
        equivalent(original, language(text, names, pins))
        stats = check_report(program, source, out, original)
        if label.startswith("all-"):
            assert len(text.splitlines()) == n + 2 and text.count("\trefine\t") == 1
        if label.startswith("cover-"):
            assert stats["covers"] and text.count("\trefine\t") and len(text) < program.stat().st_size
        if label == "five-of-nine" or "expanded" in label:
            assert stats["splits"] and not stats["fallback"]
        if n >= 64:
            assert original.total > 2**128
        if "parity" in label:
            # Ask for three simultaneous resolutions. Each pair is legal
            # in both languages and only the joint question distinguishes them.
            required = [sum(1 << i for i in range(n) if i % 9 in (k + 1, k + 2)) for k in (0, 3, 6)]
            assert bool(original.count(required)) == label.endswith("0")
            query = work / (label + "-query")
            grammar = out / "grammar.tsv"
            args = ["--source", source, "--grammar", grammar]
            for m in required:
                args.extend(["--require", f"{m:x}"])
            invoke(tool, "query-grammar", *args, "--out", query)
            invoke(tool, "verify-grammar", *args, "--result", query)
            original.verify_query(query, grammar, required, requested=0)
    assert originals["five-of-nine"].total == 5
    assert originals["missing-one"].total == 104
    assert originals["unequal"].total == 150
    assert originals["implicit"].count((3,)) == 6
    # Substituting a language with the same count and even the same
    # pairwise clade supports must invalidate replay.
    x, y = (originals[f"parity-{i}"] for i in range(2))
    assert x.total == y.total == 27 and x.keys.isdisjoint(y.keys)
    assert Counter(chain.from_iterable(x.keys)) == Counter(chain.from_iterable(y.keys))
    assert Counter(p for k in x.keys for p in combinations(k, 2)) == Counter(
        p for k in y.keys for p in combinations(k, 2))
    folder = work / "parity-0"
    args = fixtures["parity-0"]
    for name in ("grammar.tsv", "grammar.json", "RESULT.json"):
        path = folder / name
        before = path.read_bytes()
        path.write_bytes((work / "parity-1" / name).read_bytes() if name.endswith(".tsv") else before[:-2])
        invoke(tool, "verify-factor", *args, "--result", folder, reject=True)
        path.write_bytes(before)
    invoke(tool, "factor-grammar", *args, "--out", folder, reject=True)
    invoke(tool, "verify-factor", *args, "--result", folder)
    malformed = work / "overlap.tsv"
    source = work / "tips-8.pb"
    _, pins = inputs[8]
    malformed.write_text(paired(pins, True))
    altered = work / "altered.tsv"
    altered.write_text(paired(pins, False).replace(pins[1], "0" * 64))
    rejections = [
        ("overlap", ["--source", source, "--grammar", malformed]),
        ("foreign", ["--source", source, "--grammar", altered]),
        ("limited", [*fixtures["all-6"], "--work", "1"]),
        ("limbs", [*fixtures["free-127"], "--max-limbs", "1"]),
        ("filter", [*fixtures["all-6"], "--require", "3"]),
        ("draw", [*fixtures["all-6"], "--samples", "1"]),
    ]
    for label, bad in rejections:
        out = work / label
        invoke(tool, "factor-grammar", *bad, "--out", out, reject=True)
        assert not (out / "RESULT.json").exists(), label
    print(f"Verified {len(fixtures)} arbitrary grammars and {len(rejections) + 4} rejection controls")


if __name__ == "__main__":
    if not __debug__ or len(sys.argv) != 3:
        sys.exit(__doc__)
    run(Path(sys.argv[1]).resolve(strict=True), Path(sys.argv[2]).resolve())
