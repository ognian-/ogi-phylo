"""Independent literal whole-tree oracle for App307 laminar closed ports.

This file is inert on import. Only ROOT runs its finite enumeration after the
source-first barrier. No producer numerical code or responses supply answers.
The held scaffold oracle supplies only its ordinary protobuf wire codec.
"""
from itertools import product

import rs_scaffold_oracle as wire

REFERENCE = b"AAA"
MISSING = (1 << 64) - 1


def members(tree):
    return frozenset((tree,)) if isinstance(tree, str) else members(tree[0]) | members(tree[1])


def subtree(tree, wanted):
    if members(tree) == wanted:
        return tree
    if isinstance(tree, str):
        return None
    left = subtree(tree[0], wanted)
    return left if left is not None else subtree(tree[1], wanted)


def signature(tree):
    """Physical fibre key for these fixed fixtures, ignoring sibling order.

    Exact ordered trees remain emission/checkpoint authority. This key is used
    only to count physical topology aliases, never to excuse an ordered mismatch.
    """
    if isinstance(tree, str):
        return tree
    return tuple(sorted((signature(tree[0]), signature(tree[1])), key=repr))


def endpoint_costs(tree, masks, site):
    if isinstance(tree, str):
        return tuple(0 if masks[tree][site] & (1 << state) else 1000000
                     for state in range(4))
    children = [endpoint_costs(child, masks, site) for child in tree]
    return tuple(sum(min(value + (state != parent) for state, value in enumerate(row))
                     for row in children) for parent in range(4))


def fitch(tree, masks, site):
    if isinstance(tree, str):
        return 0, masks[tree][site]
    left, lm = fitch(tree[0], masks, site)
    right, rm = fitch(tree[1], masks, site)
    return left + right + int(not (lm & rm)), (lm & rm) or (lm | rm)


def score(tree, masks, reference=REFERENCE):
    """Inside mask first, then reference closure; UA is not a closed tie-break."""
    assert set(masks) == set(members(tree))
    root_rows, inside_masks, totals, uas = [], [], [], []
    for site, base in enumerate(reference):
        row = endpoint_costs(tree, masks, site)
        inside = min(row)
        states = sum(1 << state for state in range(4) if row[state] == inside)
        assert fitch(tree, masks, site) == (inside, states)
        ref = b"ACGT".index(base)
        ua = int(not states & (1 << ref))
        assert inside + ua == min(row[state] + (state != ref) for state in range(4))
        root_rows.append(row)
        inside_masks.append(states)
        totals.append(inside + ua)
        uas.append(ua)
    return dict(total=sum(totals), ua=sum(uas), root_rows=tuple(root_rows),
                inside_masks=tuple(inside_masks), site_totals=tuple(totals), site_uas=tuple(uas))


def classes(masks, reference=REFERENCE):
    names = sorted(masks)
    result = []
    for site, base in enumerate(reference):
        key = base, tuple(masks[name][site] for name in names)
        match = next((row for row in result if row["key"] == key), None)
        if match is None:
            result.append(dict(key=key, site=site, weight=1))
        else:
            match["weight"] += 1
    return result


def selection(carrier, contributors, minimum, maximum):
    """Exact current clade intersection, preorder and nearest selected parent."""
    candidates = []

    def walk(tree, real_root=False):
        if isinstance(tree, str):
            return
        wanted = members(tree)
        if not real_root and minimum <= len(wanted) <= maximum:
            candidates.append(wanted)
        walk(tree[0])
        walk(tree[1])
    walk(carrier, True)
    chosen = [wanted for wanted in candidates
              if all(subtree(tree, wanted) is not None for tree in contributors)]
    parents, depths = [], []
    for wanted in chosen:
        above = [(len(other), ordinal) for ordinal, other in enumerate(chosen) if wanted < other]
        parent = min(above)[1] if above else MISSING
        parents.append(parent)
        depth = 1
        while parent != MISSING:
            depth += 1
            supersets = [(len(other), ordinal) for ordinal, other in enumerate(chosen)
                         if chosen[parent] < other]
            parent = min(supersets)[1] if supersets else MISSING
        depths.append(depth)
    covered = sum(len(wanted) for wanted, parent in zip(chosen, parents) if parent == MISSING)
    return dict(parts=chosen, parents=parents, depths=depths, candidates=len(candidates),
                excluded=len(candidates) - len(chosen), covered=covered,
                outside=len(members(carrier)) - covered)


def local_language(contributors, wanted):
    """Raw root partitions and independent unprojected source slot options.

    This derives a tiny language from complete literal trees, before any child
    projection. It neither reads native trace nor reuses a producer binder.
    """
    partitions = []
    for source in contributors:
        root = subtree(source, wanted)
        assert root is not None and not isinstance(root, str)
        key = members(root[0]), members(root[1])
        row = next((row for row in partitions if row["key"] == key), None)
        if row is None:
            row = dict(key=key, left=[], right=[])
            partitions.append(row)
        # An admitted pair is the actual ordered pair at this contributor's
        # matched port root. A contributor with another parent partition does
        # not cross-fill these slots from arbitrary matching clades elsewhere.
        for side, value in zip(("left", "right"), root):
            if value not in row[side]:
                row[side].append(value)
    choices = []
    for partition, row in enumerate(partitions):
        for left, lhs in enumerate(row["left"]):
            for right, rhs in enumerate(row["right"]):
                choices.append(dict(coordinates=(partition, left, right), tree=(lhs, rhs)))
    return choices


def compose(carrier, parts, choices):
    """Replace the first encountered selected clade in EVERY source context."""
    ranks = {wanted: ordinal for ordinal, wanted in enumerate(parts)}
    assert len(ranks) == len(parts)
    expanded = [0] * len(parts)

    def visit(tree):
        rank = ranks.get(members(tree))
        if rank is not None:
            expanded[rank] += 1
            # The chosen root itself emits one binary node. Descend into its
            # two slots so it cannot substitute itself recursively.
            left, right = choices[rank]["tree"]
            return visit(left), visit(right)
        return tree if isinstance(tree, str) else (visit(tree[0]), visit(tree[1]))
    result = visit(carrier)
    assert expanded == [1] * len(parts), expanded
    assert members(result) == members(carrier)
    return result


def language(carrier, donors, parts):
    alternatives = [local_language((carrier, *donors), wanted) for wanted in parts]
    raw_count = 1
    for choices in alternatives:
        raw_count *= len(choices)
    rows = []
    for choices in product(*alternatives):
        result = compose(carrier, parts, choices)
        rows.append(dict(tuple=tuple(row["coordinates"] for row in choices), tree=result,
                         physical=signature(result)))
    assert len(rows) == raw_count
    return dict(alternatives=alternatives, raw_count=raw_count, rows=rows)


def tiny_name(letter):
    return "chart-tiny-" + letter


def tiny_tree(parent=0, child=1):
    a, b, c, d, e, f, g = map(tiny_name, "abcdefg")
    root = ((a, b), c) if child == 0 else ((a, c), b)
    root = ((root, d), e) if parent == 0 else (root, (d, e))
    return (root, f), g


def tiny_masks():
    return {tiny_name(letter): tuple(2 if base == "C" else 1 for base in bases)
            for letter, bases in zip("abcdefg", ("CCC", "CCC", "ACA", "ACA", "AAA", "AAA", "AAA"))}


def six_name(leaf):
    return f"chart-six-{leaf:03d}"


def six_tree(bits=0):
    roots = []
    for port in range(4):
        a, b, c = (six_name(3 * port + k) for k in range(3))
        roots.append((a, (b, c)) if bits & (1 << port) else ((a, b), c))
    return (roots[0], roots[1]), (roots[2], roots[3])


def six_masks():
    rows = ((2,2,1), (2,2,2), (1,1,2))
    return {six_name(leaf): rows[leaf % 3] for leaf in range(12)}


def chain_tree(count=65, variant=0):
    a, b, c = ("chart-chain-" + letter for letter in "abc")
    root = ((a, b), c) if variant == 0 else (a, (b, c))
    for ordinal in range(1, count):
        root = root, f"chart-chain-x{ordinal:03d}"
    return root, "chart-chain-outside"


def depth_tree(variant=0):
    a, b, c, d, e, h, i, j, z = ("chart-depth-" + x for x in "abcdehijz")
    low = ((a, b), c) if variant == 0 else (a, (b, c))
    other = ((h, i), j) if variant == 0 else (h, (i, j))
    return ((((low, d), e), other), z)


def constant_masks(tree):
    return {name: (1,1,1) for name in members(tree)}


def fixture(kind):
    if kind == "tiny":
        return tiny_tree(0,1), tiny_tree(1,0), tiny_masks(), (3,5), tiny_name("a")
    if kind == "six":
        return six_tree(0), six_tree(15), six_masks(), (3,6), six_name(0)
    if kind == "depth":
        carrier, donor = depth_tree(0), depth_tree(1)
        return carrier, donor, constant_masks(carrier), (3,5), "chart-depth-a"
    assert kind == "overflow"
    carrier, donor = chain_tree(), chain_tree(variant=1)
    return carrier, donor, constant_masks(carrier), (3,67), "chart-chain-a"


def verify_literals():
    # These assertions execute only under ROOT, before the first CLI child.
    tiny, donor, masks, band, _ = fixture("tiny")
    chosen = selection(tiny, (tiny, donor), *band)
    assert [len(part) for part in chosen["parts"]] == [5,3]
    assert (chosen["candidates"], chosen["excluded"], chosen["covered"], chosen["outside"]) == (3,1,5,2)
    expected = {(0,0): (3, ((1,3,3,3),)*3),
                (0,1): (5, ((2,4,4,4),(1,3,3,3),(2,4,4,4))),
                (1,0): (4, ((1,3,3,3),(2,3,4,4),(1,3,3,3))),
                (1,1): (6, ((2,4,4,4),(2,3,4,4),(2,4,4,4)))}
    tiny_values = {}
    for coordinates, (total, vectors) in expected.items():
        value = score(tiny_tree(*coordinates), masks)
        assert (value["total"], value["ua"], value["root_rows"]) == (total,0,vectors)
        tiny_values[signature(tiny_tree(*coordinates))] = value
    raw = language(tiny, (donor,), chosen["parts"])
    assert {row["physical"] for row in raw["rows"]} == {signature(tiny_tree(p,c)) for p,c in expected}
    assert raw["raw_count"] == 4  # Two actual parent partitions times child2.
    for parent,child in expected:
        assert sum(row["physical"] == signature(tiny_tree(parent,child)) for row in raw["rows"]) == 1
    for row in raw["rows"]:
        assert score(row["tree"],masks) == tiny_values[row["physical"]]
    assert min(value["total"] for value in tiny_values.values()) == 3
    tiny_raw_count = raw["raw_count"]

    carrier, donor, masks, band, _ = fixture("six")
    chosen = selection(carrier, (carrier, donor), *band)
    assert [len(part) for part in chosen["parts"]] == [6,3,3,6,3,3]
    raw = language(carrier, (donor,), chosen["parts"])
    assert raw["raw_count"] == 256
    fibres = {}
    for row in raw["rows"]:
        fibres.setdefault(row["physical"], []).append(row["tuple"])
    assert len(fibres) == 16 and {len(value) for value in fibres.values()} == {16}
    values = []
    for bits in range(16):
        value = score(six_tree(bits), masks)
        hx = int(bool(bits & 3)) + int(bool(bits & 12))
        hy = int(bool((15 ^ bits) & 3)) + int(bool((15 ^ bits) & 12))
        assert value["root_rows"] == ((4+hx,4,6,6),)*2 + ((4+hy,4,6,6),)
        assert (value["total"],value["ua"]) == ((13,1) if bits == 0 else (14,2) if bits == 15 else (15,3))
        assert signature(six_tree(bits)) in fibres
        values.append(value)
    assert sum(min(value["site_totals"][site] for value in values) for site in range(3)) == 12
    assert min(value["total"] for value in values) == 13

    carrier, donor, masks, band, _ = fixture("depth")
    chosen = selection(carrier, (carrier, donor), *band)
    assert len(chosen["parts"]) == 4 and max(chosen["depths"]) == 3
    assert (chosen["covered"], chosen["outside"], chosen["parents"].count(MISSING)) == (8,1,2)
    raw = language(carrier, (donor,), chosen["parts"])
    assert raw["raw_count"] == 16
    assert len({row["physical"] for row in raw["rows"]}) == 4
    for row in raw["rows"]:
        value = score(row["tree"],masks)
        assert (value["total"],value["ua"]) == (0,0)

    carrier, donor, masks, band, _ = fixture("overflow")
    chosen = selection(carrier, (carrier, donor), *band)
    assert len(chosen["parts"]) == max(chosen["depths"]) == 65
    assert (chosen["covered"], chosen["outside"]) == (67,1)
    choices = [local_language((carrier,donor), part) for part in chosen["parts"]]
    assert [len(row) for row in choices] == [2]*65
    raw_count = 1
    for row in choices:
        raw_count *= len(row)
    assert raw_count == 1 << 65 and raw_count > MISSING
    # Structural induction, not Cartesian enumeration: every proper ancestor
    # has one selected-child hole and one invariant leaf. Its two unprojected
    # contexts therefore differ only below that hole. Verify representatives
    # for both bottom choices and both all-ancestor alias selections.
    for bottom, ancestors in product(range(2), repeat=2):
        request = [row[ancestors] for row in choices]
        request[-1] = choices[-1][bottom]
        tree = compose(carrier, chosen["parts"], request)
        assert tree == (carrier if bottom == 0 else donor)
        value = score(tree,masks)
        assert (value["total"],value["ua"]) == (0,0)
    for kind in ("tiny","six","depth","overflow"):
        first, second, obs, _, _ = fixture(kind)
        assert wire.decode(wire.encode(first,obs)) == (first,obs)
        assert wire.decode(wire.encode(second,obs)) == (second,obs)
    return dict(tiny_physical_wholes=4, tiny_raw_derivations=tiny_raw_count,
                six_raw_derivations=256, six_physical_wholes=16,
                six_coherent_minimum=13, six_relaxed_bound=12, overflow_ports=65,
                overflow_raw_count=str(1 << 65), overflow_physical_wholes=2)


if __name__ == "__main__":
    import json
    print(json.dumps(dict(case="chart-independent-whole-oracle", **verify_literals()), sort_keys=True))
