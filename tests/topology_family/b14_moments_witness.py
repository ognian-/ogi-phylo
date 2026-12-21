"""Find a display attaining M3/M2 or better and one attaining the exact maximum.

python3 -B tests/topology_family/b14_moments_witness.py LARCH_DATA NEW.tsv
python3 -B tests/topology_family/b14_moments_witness.py LARCH_DATA NEW.tsv --verify
"""

import argparse
import csv
from collections import Counter, defaultdict
from fractions import Fraction
from functools import cache
from itertools import product
from math import prod
from pathlib import Path

from strassen_moments import CASES, fold, read

PUBLISHED = Path(__file__).resolve().parents[2] / "publication/A14-B14"
FIELDS = ("case graph method bound raw_routes folded_routes states products "
          "max_slot max_prefix ambiguous_splits ranks").split()


def keep(frontier, vector, witness):
    """Keep maximal vectors only. An equal vector needs just one witness."""
    if not any(vector) or vector in frontier:
        return
    weaker = []
    for other in frontier:
        if all(a <= b for a, b in zip(vector, other, strict=True)):
            return
        if all(a >= b for a, b in zip(vector, other, strict=True)):
            weaker.append(other)
    for old in weaker:
        del frontier[old]
    frontier[vector] = witness


def maximum(g):
    """Maximize routes to a single display by monotone dynamic programming."""
    groups = defaultdict(list)
    for v, slots in g.slots.items():
        groups[g.cover[v], v == g.root, tuple(slots)].append(v)
    # A strict subset has a smaller mask. Schedule the UA after its own span.
    by_span = defaultdict(list)
    links = []
    slot_width = prefix_width = products = 0
    for (span, ua, partition), parents in sorted(groups.items()):
        prefixes = {(1,) * len(parents): ()}
        for child in partition:
            choices = {}
            for values, child_id in by_span[child]:
                # This one named topology has a route count at each child.
                # Sum these counts separately for each parent's permitted edges.
                vector = tuple(sum(values.get(w, 0) for w in g.slots[v][child]) for v in parents)
                keep(choices, vector, child_id)
            joined = {}
            for left, prefix in prefixes.items():
                for right, child_id in choices.items():
                    # Preserve a common physical parent across all slots.
                    keep(joined, tuple(a * b for a, b in zip(left, right, strict=True)), prefix + (child_id,))
            products += len(prefixes) * len(choices)
            prefixes = joined
            slot_width = max(slot_width, len(choices))
            prefix_width = max(prefix_width, len(prefixes))
        for vector, branch in prefixes.items():
            by_span[span].append((dict(zip(parents, vector, strict=True)), len(links)))
            links.append((span, partition, branch))
    assert ua and parents == [g.root]
    (best,), = prefixes
    selected = {}
    stack = list(links[-1][2])
    while stack:
        span, partition, children = links[stack.pop()]
        selected[span] = partition
        stack.extend(children)
    return selected, best, (len(links), products, slot_width, prefix_width)


def choose(g, powers):
    """Condition both orders on exactly the same successive split decisions."""
    # The first decision after the UA concerns the full clade itself.
    parts = {v: tuple(rows) for v, rows in g.slots.items()}
    blocks = {}
    for v, rows in g.slots.items():
        blocks[v] = {}
        for span, targets in rows.items():
            bucket = defaultdict(list)
            for w in targets:
                bucket[parts[w]].append(w)
            blocks[v][span] = bucket

    def aligned(nodes, span):
        rows = [blocks[x][span] for x in nodes]
        for partition in set.intersection(*(set(r) for r in rows)):
            for children in product(*(r[partition] for r in rows)):
                yield tuple(sorted(children))

    # Order matters for multiplicity, but permutations share the same count.
    @cache
    def slot(nodes, span):
        return sum(inside(t) for t in aligned(nodes, span))

    @cache
    def inside(nodes):
        return prod(slot(nodes, span) for span in parts[nodes[0]])

    selected = {}

    def condition(weights):
        # Each entry counts whole synchronized routes with that tuple at
        # this address. Discard zero rows before taking ratios.
        totals = []
        for rows in weights:
            group = Counter()
            for nodes, value in rows.items():
                group[parts[nodes[0]]] += value
            totals.append(group)
        pair, triple = totals
        assert pair and pair.keys() == triple.keys()
        choice = max(sorted(pair), key=lambda p: Fraction(triple[p], pair[p]))
        masses = [{t: w for t, w in rows.items() if parts[t[0]] == choice} for rows in weights]
        first_node = next(iter(masses[0]))[0]
        if first_node != g.root:
            selected[g.cover[first_node]] = choice
        for span in choice:
            # Remove the unrestricted child factor, keeping every sibling
            # and ancestor fixed in the two ordered-tuple measures.
            below = []
            for rows in masses:
                targets = Counter()
                for nodes, value in rows.items():
                    exterior, rem = divmod(value, slot(nodes, span))
                    assert not rem
                    rows[nodes] = exterior
                    for children in aligned(nodes, span):
                        if ways := inside(children):
                            targets[children] += exterior * ways
                below.append(targets)
            # The selected subtree supplies the exact new factor for each
            # tuple of physical child nodes, including impossible choices.
            restricted = condition(below)
            for rows, selected_children in zip(masses, restricted, strict=True):
                for nodes, exterior in list(rows.items()):
                    ways = sum(selected_children.get(t, 0) for t in aligned(nodes, span))
                    if ways:
                        rows[nodes] = exterior * ways
                    else:
                        del rows[nodes]
        # The tuple has now selected a single named subtree. Return each
        # tuple's own contribution after stripping off exterior weights.
        assert sum(masses[1].values()) * sum(pair.values()) >= sum(masses[0].values()) * sum(triple.values())
        for rows, original in zip(masses, weights, strict=True):
            for nodes, value in rows.items():
                exterior, rem = divmod(original[nodes], inside(nodes))
                assert not rem
                rows[nodes], rem = divmod(value, exterior)
                assert not rem
        return masses

    roots = [(g.root,) * k for k in (2, 3)]
    assert tuple(map(inside, roots)) == powers
    counts = condition([{t: inside(t)} for t in roots])
    a, b = [rows[t] for rows, t in zip(counts, roots, strict=True)]
    assert a**3 == b**2 and b * powers[0] >= a * powers[1]
    slot.cache_clear()
    inside.cache_clear()
    return selected, b // a



def alternatives(graph):
    index = defaultdict(set)
    for v, slots in graph.slots.items():
        if v != graph.root:
            index[graph.cover[v]].add(tuple(slots))
    return {span: sorted(parts) for span, parts in index.items()}


def encode(graph, selected):
    index = alternatives(graph)
    digits = []
    stack = [graph.cover[graph.root]]
    while stack:
        span = stack.pop()
        partition = selected[span]
        if len(index[span]) > 1:
            digits.append(index[span].index(partition))
        stack.extend(reversed(partition))
    return digits


def replay(graph, digits):
    # Decode on the unmodified graph. A signature fold preserves all
    # child partitions, though it can change which routes realize them.
    index = alternatives(graph)
    decisions = iter(digits)
    split = {}
    stack = [graph.cover[graph.root]]
    while stack:
        span = stack.pop()
        options = index[span]
        rank = next(decisions) if len(options) > 1 else 0
        assert span not in split and 0 <= rank < len(options)
        split[span] = options[rank]
        stack.extend(reversed(split[span]))
    assert next(decisions, None) is None
    # A single scalar per physical node. No moments or exterior weights.
    counts = {}
    for v, slots in graph.slots.items():
        if v == graph.root or split.get(graph.cover[v]) == tuple(slots):
            counts[v] = prod(sum(counts[t] for t in targets) for targets in slots.values())
        else:
            counts[v] = 0
    return counts[graph.root]


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("data", type=Path)
    parser.add_argument("table", type=Path)
    parser.add_argument("--verify", action="store_true")
    parser.add_argument("--moments", type=Path, default=PUBLISHED / "b14-moments.tsv")
    args = parser.parse_args()
    if not __debug__:
        parser.error("checks require assertions")
    with args.moments.open() as stream:
        powers = {(r["case"], r["graph"]): (int(r["square"]), int(r["cube"]))
                  for r in csv.DictReader(stream, delimiter="\t")}
    history = []
    if args.verify:
        with args.table.open() as stream:
            history = list(csv.DictReader(stream, delimiter="\t"))
    results = []
    for case, (filename, pin, mode) in CASES.items():
        raw, _ = read(args.data / filename, pin, mode)
        folded = fold(raw)
        for tag, graph in (("raw", raw), ("signature_fold", folded)):
            square, cube = powers[case, tag]
            bound = (cube + square - 1) // square
            previous = bound
            for method in ("ratio", "maximum"):
                stats = ("-",) * 4
                if method == "maximum":
                    selected, exact, stats = maximum(graph)
                elif not args.verify:
                    selected, exact = choose(graph, (square, cube))
                if args.verify:
                    ranks = history[len(results)]["ranks"]
                    digits = list(map(int, ranks.split(","))) if ranks else []
                else:
                    digits = encode(raw, selected)
                a, b = replay(raw, digits), replay(folded, digits)
                target = a if tag == "raw" else b
                assert a >= b > 0 and target >= previous
                if method == "maximum" or not args.verify:
                    assert target == exact
                previous = target
                row = (case, tag, method, bound, a, b, *stats, len(digits), ",".join(map(str, digits)))
                results.append(dict(zip(FIELDS, map(str, row), strict=True)))
                print(*row[:-1], flush=True)
    if args.verify:
        assert results == history
    else:
        with args.table.open("x") as stream:
            out = csv.DictWriter(stream, fieldnames=FIELDS, delimiter="\t", lineterminator="\n")
            out.writeheader()
            out.writerows(results)


if __name__ == "__main__":
    main()
