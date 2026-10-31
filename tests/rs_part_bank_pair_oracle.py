"""Literal two-cut domains and full-tree Fitch, independent of native pair code.

Only the qualified test process calls this scorer. Authors inspect/AST-parse it
without executing fixture construction, domain enumeration or scoring.
"""
import test_larch3_rs_part_partitions_cli as old

ANCHOR_A, ANCHOR_B = frozenset("abcd"), frozenset("efgh")
SELECTOR_A = 'clade("a-full-original-profile-name",4)'
SELECTOR_B = 'clade("e-full-original-profile-name",4)'


def anchor(leaves, alternative=0, reversed_children=False):
    a, b, c, d = leaves
    children = (((a, b), c) if not alternative else (a, (b, c))), d
    return tuple(reversed(children)) if reversed_children else children


def display(a=0, b=0, *, donor=False, partitioned=False):
    left = anchor("abcd", a, partitioned and bool(a))
    right = anchor("efgh", b, partitioned and bool(b))
    return ((left, "i"), (right, "j")) if donor else ((left, right), ("i", "j"))


def observations(tie=False):
    if tie:
        return "C", tuple((value,) for value in (2, 2, 1, 1, 15, 15, 15, 15, 15, 15))
    # First column repeats; six complete classes carry seven original sites.
    columns = ((1, 2, 2, 4, 1, 2, 2, 4, 1, 1),
               (1, 2, 2, 4, 1, 2, 2, 4, 1, 1),
               (2, 1, 1, 4, 2, 1, 1, 4, 2, 2),
               (2,) * 10, (15,) * 10, (8,) + (1,) * 9, (1,) * 10)
    return "AACATAG", tuple(tuple(column[leaf] for column in columns) for leaf in range(10))


def members(tree):
    return frozenset((tree,)) if isinstance(tree, str) else members(tree[0]) | members(tree[1])


def subtree(tree, wanted):
    found = []

    def visit(part):
        if members(part) == wanted:
            found.append(part)
        if not isinstance(part, str):
            visit(part[0]); visit(part[1])
    visit(tree)
    if len(found) != 1 or isinstance(found[0], str):
        raise ValueError("one exact internal named clade required")
    return found[0]


def family(sources, wanted, mode="partitioned"):
    parts, contributions = [], []
    for source, tree in enumerate(sources):
        children = subtree(tree, wanted)
        partition = tuple(members(child) for child in children)
        matches = [p for p, part in enumerate(parts) if part["members"] == partition]
        if not matches:
            if parts and mode == "strict":
                raise ValueError("strict ordered child members differ")
            matches = [len(parts)]
            parts.append(dict(members=partition, options=[[], []]))
        p, = matches
        choices = []
        for side, child in enumerate(children):
            options = parts[p]["options"][side]
            if child not in options:
                options.append(child)
            choices.append(options.index(child))
        contributions.append((source, p, tuple(choices)))
    rows, displays, coordinates, offset = [], [], [], 0
    for p, part in enumerate(parts):
        left, right = part["options"]
        rows.append(dict(left_leaves=len(part["members"][0]), right_leaves=len(part["members"][1]),
                         left_options=len(left), right_options=len(right),
                         derivation_offset=offset, derivations=len(left) * len(right)))
        for a, x in enumerate(left):
            for b, y in enumerate(right):
                displays.append((x, y)); coordinates.append((p, a, b))
        offset += len(left) * len(right)
    return dict(rows=rows, displays=displays, coordinates=coordinates,
                derivations=offset, contributions=contributions)


def retained(sources, anchor, mode="partitioned"):
    kept = [sources[0]]
    for source in sources[1:]:
        before = family(kept, anchor, mode)["derivations"]
        if family((*kept, source), anchor, mode)["derivations"] > before:
            kept.append(source)
    return tuple(kept)


def splice_two(carrier, anchor_a, replacement_a, anchor_b, replacement_b):
    if anchor_a & anchor_b:
        raise ValueError("pair clades overlap")
    replaced = [0, 0]

    def visit(part):
        clade = members(part)
        if clade == anchor_a:
            replaced[0] += 1
            return replacement_a
        if clade == anchor_b:
            replaced[1] += 1
            return replacement_b
        return part if isinstance(part, str) else (visit(part[0]), visit(part[1]))
    result = visit(carrier)
    if replaced != [1, 1] or members(result) != members(carrier):
        raise AssertionError("two whole named clades and frozen outside required")
    return result


def domain(sources, anchor_a, anchor_b, mode="partitioned"):
    kept = retained(sources, anchor_a, mode)
    a, b = family(kept, anchor_a, mode), family(kept, anchor_b, mode)
    trees = tuple(splice_two(sources[0], anchor_a, x, anchor_b, y)
                  for x in a["displays"] for y in b["displays"])
    return dict(a=a, b=b, sources=kept, trees=trees, derivations=len(trees))


def score(tree, reference, masks):
    """Every original column, ambiguous terminal mask and fixed UA closure."""
    total = ua = 0
    for site, base in enumerate(reference):
        changes = 0

        def visit(part):
            nonlocal changes
            if isinstance(part, str):
                return masks[ord(part) - ord("a")][site]
            left, right = visit(part[0]), visit(part[1])
            common = left & right
            if not common:
                changes += 1
            return common or left | right
        root = visit(tree)
        closure = not root & (1 << "ACGT".index(base))
        total += changes + closure
        ua += closure
    return total, ua


def prediction(declared, observations):
    values = tuple(score(tree, *observations) for tree in declared["trees"])
    selected = min(range(len(values)), key=lambda i: values[i][0])
    a, b = divmod(selected, declared["b"]["derivations"])
    return dict(values=values, selected=selected, selected_a=a, selected_b=b,
                tree=declared["trees"][selected], value=values[selected])
