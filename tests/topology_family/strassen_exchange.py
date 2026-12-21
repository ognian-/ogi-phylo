"""d10 exchange test for exact products of optimum languages.

python3 -B tests/topology_family/strassen_exchange.py RESULTS_ROOT OUT_DIR
Compare to the full shared-query DP in strassen_windows.py.
"""

import argparse
import csv
from collections import Counter, defaultdict
from itertools import combinations
from math import prod
from pathlib import Path

from a13_response_junction import Fitch
from campaign import table
from optimal import check
from strassen_founders import chart, productions
from strassen_windows import labels, paths, supports


def pair(f, left, right):
    x, u = left
    y, v = right
    m, c = f.join(x, y)
    return m, u + v + c


def extend(f, target, left, right):
    for x, u in left.items():
        for y, v in right.items():
            target[pair(f, x, y)] += u * v


def forward(f, rules, require=()):
    inside = {m: {(v, 0): 1} for m, v in f.leaves.items()}
    for parent, alternatives in rules.items():
        dest = inside[parent] = Counter()
        for a, b in alternatives:
            if any(x != parent and x & parent == x and x & a and x & b for x in require):
                continue
            extend(f, dest, inside[a], inside[b])
    return inside


def reverse(f, rules, inside, root):
    outside = defaultdict(Counter)
    outside[root].update(inside[0])
    for parent in reversed(rules):
        for a, b in rules[parent]:
            extend(f, outside[a], outside[parent], inside[b])
            extend(f, outside[b], outside[parent], inside[a])
    return outside


def optimal(f, inside, root):
    return sum(k for p, k in inside[root].items() if pair(f, p, (f.leaves[0], 0))[1] == 629)


def rectangular(f, left, right, total, best):
    # Every context combines with every subtree on this universal clade.
    check(sum(left.values()) * sum(right.values()) == total, "not a universal clade")
    hits = {(x, y) for x in left for y in right if pair(f, x, y)[1] == 629}
    check(sum(left[x] * right[y] for x, y in hits) == best, "lost optima")
    ix, iy = len({x for x, _ in hits}), len({y for _, y in hits})
    return ix, iy, len(hits), ix * iy == len(hits)


def interfaces(f, cuts, inside, outside):
    """Finite costs of every swap on the two nonrectangular boundaries."""
    for m, (nx, ny, _, ok) in cuts.items():
        if ok:
            continue
        left, right = inside[m], outside[m]
        prices = {(x, y): pair(f, x, y)[1] for x in left for y in right}
        xs = sorted({x for (x, y), v in prices.items() if v == 629})
        ys = sorted({y for (x, y), v in prices.items() if v == 629})
        check(len(xs) == nx and len(ys) == ny, "wrong interface size")
        for i, x in enumerate(xs):
            for j, y in enumerate(ys):
                yield [hex(m), m.bit_count(), i, j, left[x], right[y], prices[x, y] - 629]


def freeze(rules, owner, part, anchor):
    # Keep one founder's choices at every parent outside this component.
    return {m: choices if owner[m] == part else anchor.get(m, ()) for m, choices in rules.items()}


def queries(trees, f, rules, root, owner, structural):
    vertices = labels(trees, lambda x: 2 <= x < len(trees))
    tags = dict(zip(vertices, supports(vertices, trees), strict=True))
    collisions = Path(__file__).resolve().parents[2] / "publication/strassen/d10-collisions.tsv"
    with collisions.open() as stream:
        oracle = {frozenset(int(x, 16) for x in r["query"].split(",")): r["grammar_best"]
                  for r in csv.DictReader(stream, delimiter="\t")}
    anchor = productions(trees[:1], len(f.leaves) - 1)
    panels = {}
    counts = defaultdict(Counter)
    for t in combinations(vertices, 3):
        a, b, c = (tags[x] for x in t)
        if not (a & b and b & c and a & c) or a & b & c:
            continue
        parts = {owner[x] for x in t}
        units = {structural[x] for x in t}
        expected = oracle.pop(frozenset(t), "629")
        check(len(units) == 1 or expected != "absent", "structural splicing failed")
        if len(parts) == 1:
            part, = parts
            if part not in panels:
                panels[part] = freeze(rules, owner, part, anchor)
            inside = forward(f, panels[part], t)
            possible = optimal(f, inside, root) > 0
            check(bool(inside[root]) == (expected != "absent"), "wrong structural projection")
        else:
            # At most two requests per component, each with a common optimal founder.
            possible = True
        check(possible == (expected == "629"), "exchange disagrees with global query DP")
        counts[len(units), len(parts)][expected] += 1
    check(not oracle and sum(sum(v.values()) for v in counts.values()) == 123379, "incomplete queries")
    for (x, y), row in sorted(counts.items()):
        yield [x, y, row["629"], row["630"], row["absent"]]


def local_classes(f, rules, inside, root):
    """Compute exactly the same partition without building outside profiles."""
    incoming = defaultdict(list)
    for c, alternatives in rules.items():
        for a, b in alternatives:
            incoming[a].append((c, b))
            incoming[b].append((c, a))
    result = {}
    attempts = 0
    for m in sorted(set(inside) - {0}, reverse=True):
        labels = {}
        for x in sorted(inside[m]):
            if m == root:
                if pair(f, x, (f.leaves[0], 0))[1] == 629:
                    result[m, x] = 0
                continue
            signature = set()
            for c, sibling in incoming[m]:
                for y in inside[sibling]:
                    attempts += 1
                    label = result.get((c, pair(f, x, y)))
                    if label is not None:
                        signature.add((c, sibling, y, label))
            if signature:
                result[m, x] = labels.setdefault(frozenset(signature), len(labels))
    print(attempts, "directed sibling checks")
    return result


def compress(f, rules, inside, outside, root, best, out):
    """Minimal live states at each named clade for this finite optimum language."""
    index, groups, edges, nodes = {}, {}, [], []
    for m in sorted(set(inside) - {0}):
        rows = defaultdict(list)
        for x in sorted(inside[m]):
            hits = frozenset(y for y in outside[m] if pair(f, x, y)[1] == 629)
            if hits:
                rows[hits].append(x)
        groups[m] = len(rows)
        for xs in rows.values():
            i = len(nodes)
            for x in xs:
                index[m, x] = i
            nodes.append([i, hex(m), len(xs), sum(inside[m][x] for x in xs)])

    # Compare both partitions, including all dropped profiles.
    local = local_classes(f, rules, inside, root)
    check(index.keys() == local.keys(), "live sets disagree")
    classes = {(m, local[m, x], i) for (m, x), i in index.items()}
    check(len(classes) == len(nodes) == len({(m, j) for m, j, _ in classes}), "failed local quotient")
    print(sum(len(inside[m]) * len(outside[m]) for m in outside), "exterior profile pairs")

    # Map each pair of child classes to exactly one parent class or rejection.
    # Check every representative, including combinations with no accepting context.
    dest = {}
    for c, alternatives in rules.items():
        for a, b in sorted(alternatives):
            for x in inside[a]:
                for y in inside[b]:
                    k = index.get((c, pair(f, x, y)))
                    if (a, x) not in index or (b, y) not in index:
                        check(k is None, "dead child can still win")
                        continue
                    u, v = index[a, x], index[b, y]
                    check(dest.setdefault((u, v), k) == k, "hidden dependence on representative")
    for (u, v), k in dest.items():
        if k is not None:
            edges.append([k, u, v])

    table(out / "d10-states.tsv", "state clade profiles trees", nodes)
    table(out / "d10-rules.tsv", "state left right", sorted(edges))
    check(groups[root] == 1, "wrong final state")
    verify(f, rules, root, best, out)
    print("Including tips:", sum(len(x) for m, x in inside.items() if m), "raw states,",
          len(index), "live,", len(nodes), "quotient,", len(edges), "splits,", Counter(groups.values()))


def verify(f, rules, root, best, out):
    """Read back and re-expand the grammar. Price every represented profile."""
    def rows(name):
        with (out / f"d10-{name}.tsv").open() as stream:
            return [tuple(int(field, 0) for field in row) for row in list(csv.reader(stream, delimiter="\t"))[1:]]

    edges, transitions = defaultdict(list), set()
    for k, u, v in rows("rules"):
        check((u, v) not in transitions, "ambiguous transition")
        transitions.add((u, v))
        edges[k].append((u, v))
    spans, hist, roots, tips = {}, {}, [], set()
    for k, m, size, trees in rows("states"):
        check(k not in hist, "duplicated state")
        spans[k] = m
        values = hist[k] = Counter()
        if m.bit_count() == 1:
            check(m not in tips and k not in edges, "ambiguous tip")
            tips.add(m)
            values[f.leaves[m], 0] = 1
        else:
            for u, v in edges.pop(k, []):
                check((spans[u], spans[v]) in rules[m], "invented split")
                extend(f, values, hist[u], hist[v])
        check(len(values) == size and sum(values.values()) == trees > 0, "wrong state count")
        if m == root:
            roots.append(k)
    final, = roots
    check(not edges and all(pair(f, x, (f.leaves[0], 0))[1] == 629 for x in hist[final]),
          "accepts a nonoptimal tree")
    check(sum(hist[final].values()) == best, "incomplete optimum grammar")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("source", type=Path)
    parser.add_argument("out", type=Path)
    args = parser.parse_args()
    args.out.mkdir(parents=True, exist_ok=True)
    _, trees, columns, n = paths(args.source)
    root = (1 << n) - 1
    common = frozenset.intersection(*trees) | {root}
    rules = dict(sorted(productions(trees, n).items()))
    scores, _ = chart(rules, columns, n, set())
    check(min(scores) == 629, "founder grammar changed")
    f = Fitch(columns)
    inside = forward(f, rules)
    outside = reverse(f, rules, inside, root)
    compress(f, rules, inside, outside, root, scores[629], args.out)
    cuts = {m: rectangular(f, inside[m], outside[m], sum(scores.values()), scores[629])
            for m in sorted(common)}
    separated = {m for m in cuts if cuts[m][-1]}

    def owners(boundaries):
        # Descendant masks form a hierarchy within the common clades.
        return {v: min(m for m in boundaries if v & m == v) for v in rules}

    owner = owners(separated)
    factors = {}
    for tree in (trees[0], trees[-1]):
        anchor = productions([tree], n)
        for m in sorted(separated):
            local = forward(f, freeze(rules, owner, m, anchor))
            count = optimal(f, local, root)
            check(factors.setdefault(m, count) == count, "factor depends on anchor")
    check(prod(factors.values()) == scores[629], "wrong optimal product")
    table(args.out / "d10-exchange.tsv", "clade tips insides outsides pairs exchangeable local_optima",
          [[hex(m), m.bit_count(), x, y, k, int(ok), factors.get(m, "-")]
           for m, (x, y, k, ok) in cuts.items()])
    table(args.out / "d10-interfaces.tsv", "clade tips inside outside inside_count outside_count excess",
          list(interfaces(f, cuts, inside, outside)))
    locality = list(queries(trees, f, rules, root, owner, owners(common)))
    table(args.out / "d10-locality.tsv", "structural_parts optimal_parts at629 first630 absent", locality)
    print(len(factors), "exchangeable cuts,", sum(x > 1 for x in factors.values()),
          "nontrivial factors, largest", max(factors.values()), "product", prod(factors.values()))


if __name__ == "__main__":
    main()
