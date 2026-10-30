"""Literal resident-partition domain, independent of native banks and rows.

Only the project test process calls the scorer. Test authors use source/AST
inspection and never execute this oracle while preparing the campaign.
"""
import test_larch3_rs_part_partitions_cli as old
import test_larch3_rs_part_four_partitions_cli as four

MODES = ("rs_part_bank_joint", "rs_part_bank_bnb",
         "rs_part_bank_bnb_cached", "rs_part_bank_bnb_cached_early")
ANCHOR_MEMBERS = frozenset("abcdef")


def members(tree):
    return frozenset((tree,)) if isinstance(tree, str) else frozenset().union(*(members(x) for x in tree))


def selected(tree):
    found = []

    def visit(part):
        if members(part) == ANCHOR_MEMBERS:
            found.append(part)
        if not isinstance(part, str):
            for child in part:
                visit(child)
    visit(tree)
    if len(found) != 1 or len(found[0]) != 2:
        raise AssertionError("one complete exact ordered binary anchor required")
    return found[0]


def splice(carrier, children):
    replaced = 0

    def visit(part):
        nonlocal replaced
        if members(part) == ANCHOR_MEMBERS:
            replaced += 1
            return children
        return part if isinstance(part, str) else tuple(visit(child) for child in part)
    result = visit(carrier)
    if replaced != 1 or members(result) != frozenset("abcdefgh"):
        raise AssertionError("one frozen whole-carrier substitution required")
    return result


def family(sources):
    """First exact ordered member pairs, then partition-local tuple equality."""
    parts, contributions = [], []
    for source, tree in enumerate(sources):
        children = selected(tree)
        identity = tuple(members(child) for child in children)
        matching = [index for index, part in enumerate(parts) if part["members"] == identity]
        if not matching:
            matching = [len(parts)]
            parts.append(dict(members=identity, options=[[], []]))
        partition, = matching
        choices = []
        for slot, child in enumerate(children):
            options = parts[partition]["options"][slot]
            if child not in options:
                options.append(child)
            choices.append(options.index(child))
        contributions.append((source, partition, tuple(choices)))
    groups, rows, offset = [], [], 0
    for part in parts:
        left, right = part["options"]
        groups.append(tuple(tuple(splice(sources[0], (a, b)) for b in right) for a in left))
        count = len(left) * len(right)
        rows.append(dict(left_leaves=len(part["members"][0]), right_leaves=len(part["members"][1]),
                         left_options=len(left), right_options=len(right),
                         derivation_offset=offset, derivations=count))
        offset += count
    return dict(groups=tuple(groups), rows=rows, derivations=offset, contributions=contributions)


def prediction(domain, declared, command, width=1):
    bounded, cached, early = "bnb" in command, "cached" in command, command.endswith("early")
    values, selected, classes, _, counts = old.oracle(domain, declared["groups"], bounded, early, width)
    coordinates = [(p, left, right, left * len(alternatives) + right)
                   for p, partition in enumerate(declared["groups"])
                   for left, alternatives in enumerate(partition)
                   for right in range(len(alternatives))]
    searched = declared["rows"]
    if bounded and searched[0]["left_options"] == searched[0]["right_options"] == 1:
        searched = searched[1:]
    return dict(values=values, selected=selected, coordinate=coordinates[selected], classes=classes,
                counts=counts, bounded=bounded, cached=cached, early=early,
                searched=searched, trees=[tree for group in declared["groups"] for row in group for tree in row])


def four_sources():
    return tuple(four.display(p, donor=p != 0) for p in range(4))


def five_sources():
    return old.carrier(), old.display(0, 0, donor=True), old.display(1, 1, donor=True)


def tie_data():
    return "A", tuple((mask,) for mask in (1, 1, 1, 2, 1, 2, 2, 3))
