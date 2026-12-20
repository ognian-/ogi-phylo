#!/usr/bin/env python3
"""Independent exact check for a saturated cover bound with resolvable stars.

Run python3 -B tests/topology_family/quotas.py WITNESS.pb [RESULT_DIR ...].
Only the reference and the named observations set the search problem. The
literal witness provides an attainable score. An open lower bound or a star
with unresolved pricing raises instead of returning a partial family.
"""

import argparse
import json
from collections import Counter
from functools import cache
from hashlib import sha256
from itertools import combinations
from math import prod
from pathlib import Path

from independent import hierarchy, replay
from optimal import check
from refinements import indexed, masks


def data(witness):
    graph = replay.native(witness)
    obs, _, _, score, _ = replay.parse_tree(graph, literal=True)
    identity = replay.bound["reference_and_observations_pin"](obs, graph.reference, graph.reference_id)
    names = sorted(obs)
    columns = [bytearray([1 << b"ACGT".index(x)]) * (len(names) + 1) for x in graph.reference.upper()]
    for j, name in enumerate(names):
        for pos, mask in obs[name]:
            columns[pos - 1][j] = mask

    # Tip ranks come first. The additional UA terminal is last.
    base = fixed = 0
    weights = Counter()
    sites = {}
    for site, col in enumerate(columns, 1):
        frequencies = Counter(col)
        base += len(frequencies) - 1
        if sum(v > 1 for v in frequencies.values()) < 2:
            fixed += len(frequencies) - 1
            continue
        blocks = {}
        for j, x in enumerate(col):
            blocks[x] = blocks.get(x, 0) | (1 << j)
        pattern = tuple(sorted(blocks.values()))
        sites.setdefault(pattern, site)
        weights[sites[pattern]] += 1
    return names, identity, score, base, fixed, {i: p for p, i in sites.items()}, weights


def conflict(p, q):
    """Peel all leaves of the bipartite state-incidence graph to detect a cycle."""
    edges = {(a, b) for a in p for b in q if a & b}
    while edges:
        left, right = (Counter(e[i] for e in edges) for i in range(2))
        keep = {(a, b) for a, b in edges if left[a] >= 2 and right[b] >= 2}
        if keep == edges:
            return True
        edges = keep
    return False


def covers(patterns, weights, allowance):
    neighbors = {i: set() for i in patterns}
    for i, j in combinations(patterns, 2):
        if conflict(patterns[i], patterns[j]):
            neighbors[i].add(j)
            neighbors[j].add(i)

    # Paying for a site group uses one extra change per equivalent column.
    # Omitting it from a cover forces every neighbor into the cover. The
    # branches are disjoint. Any cheaper cover would invalidate saturation.
    def visit(live, paid, left):
        if left < 0:
            return
        pivot = max(live, key=lambda x: len(live & neighbors[x]), default=None)
        if pivot is None or not live & neighbors[pivot]:
            check(left == 0, "an admissible cheaper cover prevents quota attribution")
            yield tuple(sorted(paid))
            return
        rest = live - {pivot}
        required = rest & neighbors[pivot]
        yield from visit(rest, paid | {pivot}, left - weights[pivot])
        yield from visit(rest - required, paid | required, left - sum(weights[x] for x in required))

    return sorted(visit(set(patterns), set(), allowance))


def costs(tree, blocks):
    """Scalar Sankoff on a fixed, possibly multifurcating tree with a UA stem."""
    states = range(len(blocks))

    def message(node):
        if node not in tree:
            return [int(not (node & block)) for block in blocks]
        child = [message(x) for x in tree[node]]
        raw = list(map(sum, zip(*child)))
        return [min(raw[k] + (j != k) for k in states) for j in states]

    # Integer mask order puts the block containing the UA last.
    return message(max(tree))[-1]


def refinement_count(tree):
    return prod(prod(range(1, 2 * len(children) - 2, 2)) for children in tree.values())


def crossing(clades):
    return any(a & b and a & ~b and b & ~a for a, b in combinations(clades, 2))


def forced(tree, blocks, quota):
    """Find necessary local edges using explicit conditional cost vectors."""
    root = max(tree)
    ua = root + 1
    graph = {node: list(children) for node, children in tree.items()}
    for parent, children in tree.items():
        for child in children:
            graph.setdefault(child, []).append(parent)
    graph[root].append(ua)
    graph[ua] = [root]
    states = range(len(blocks))
    palettes = [subset for k in range(1, len(blocks) + 1) for subset in combinations(states, k)]

    @cache
    def directed(branch, parent):
        if len(graph[branch]) == 1:
            return tuple(int(not branch & b) for b in blocks)
        incoming = [directed(x, branch) for x in graph[branch] if x != parent]
        # At a junction, a connected palette P costs at least |P|-1.
        # Let every other branch pick its own best attachment to P.
        fee = {p: len(p) - 1 + sum(min(row[k] for k in p) for row in incoming) for p in palettes}
        return tuple(min(fee[p] for p in palettes if k in p) for k in states)

    edges = set()
    for node, children in tree.items():
        messages = [directed(x, node) for x in graph[node]]
        budget = quota - sum(min(row) for row in messages)
        if budget < 0:
            return None
        terminals = [{k for k in states if row[k] == min(row)} for row in messages]
        hitting = [p for p in palettes if all(t.intersection(p) for t in terminals)]
        if len(hitting[0]) - 1 > budget:
            return None
        if budget != 1 or len(hitting[0]) != 2 or (len(hitting) > 1 and len(hitting[1]) == 2):
            continue
        # The unique two-state palette must be connected by one change.
        # If every terminal picks a unique endpoint, this specifies the split.
        colors = [t.intersection(hitting[0]) for t in terminals]
        if all(len(c) == 1 for c in colors):
            side = [x for x, c in zip(children, colors) if c != colors[-1]]
            if 1 < len(side) < len(children):
                edges.add(sum(side))
    directed.cache_clear()
    return edges


def resolve(n, patterns, weights, fixed, paid, upper):
    full = (1 << n) - 1
    clades = {p[0] for i, p in patterns.items() if len(p) == 2 and i not in paid}
    rounds = 0
    while True:
        tree = hierarchy(n, [*clades, full])
        extra = set()
        total = fixed
        for site, blocks in patterns.items():
            value = costs(tree, blocks)
            total += weights[site] * value
            quota = len(blocks) - 1 + int(site in paid)
            if value < quota:
                return None
            if value > quota:
                new = forced(tree, blocks, quota)
                if new is None:
                    return None
                extra.update(new)
        if not extra:
            check(total == upper, "a quota still needs a nontrivial refinement")
            break
        check(not extra & clades, "nonproductive quota round")
        if crossing(extra):
            return None
        clades.update(extra)
        rounds += 1

    # Copy each multifurcation's state throughout any resolution. This cannot
    # increase a column's score. Saturation forbids decreasing even one.
    return clades, refinement_count(tree), rounds, max(map(len, tree.values()))


def sample_export(path, names, identity, key, upper):
    graph = replay.native(path)
    obs, children, root, score, _ = replay.parse_tree(graph, literal=True)
    pins = replay.bound["reference_and_observations_pin"](obs, graph.reference, graph.reference_id)
    check(identity == pins and score == upper, "sample witness identity or score mismatch")
    ranks = {name: 1 << i for i, name in enumerate(names)}
    seen = set()

    def walk(v):
        if not children[v]:
            return ranks[graph.names[v]]
        check(len(children[v]) == 2, "sample witness is not binary")
        mask = sum(walk(x) for x in children[v])
        seen.add(mask)
        return mask

    top, = children[root]
    whole = walk(top)
    check(whole == (1 << len(names)) - 1 and seen == key | {whole}, "different first witness")


def compare(directory, witness, names, identity, upper, base, patterns, answers, total):
    info = json.loads((directory / "RESULT.json").read_text())
    check(info["complete"] is True and info["global_coverage"] is True, "missing global claim")
    check(info["source_sha256"] == sha256(witness.read_bytes()).hexdigest(), "different source")
    check(info["minimum_changes"] == upper and info["distinct_floor"] == base, "wrong optimal score")
    check(info["cover_cost"] == upper - base and info["informative_patterns"] == len(patterns),
          "different residual problem")
    check((info["reference_sha256"], info["observations_sha256"]) == identity, "different observations")
    check(info["mask_order"] == [x.decode() for x in names], "different named ranks")
    check(info["represented_trees"] == str(total), "wrong union count")
    rows = info["covers"]
    keys = [tuple(sorted(row["paid_sites"])) for row in rows]
    check(sorted(keys) == sorted(answers), "different cover partition")
    required = [set() for _ in rows]
    for line in (directory / "hierarchy.tsv").read_text().splitlines():
        index, mask = line.split("\t")
        i, x = int(index), int(mask, 16)
        check(0 <= i < len(rows) and x not in required[i], "invalid hierarchy entry")
        required[i].add(x)
    for i, key in enumerate(keys):
        row = rows[i]
        answer = answers[key]
        if answer is None:
            check(row["status"] == "impossible" and not required[i] and row["represented_trees"] == "0",
                  "nonempty impossible cover")
            continue
        clades, count, rounds, arity = answer
        check(row["status"] == "resolved" and row["star_score"] == upper, "unresolved star")
        check(row["forced_clades"] == len(clades) and row["max_arity"] == arity, "wrong region size")
        check(row["represented_trees"] == str(count) and row["rounds"] == rounds, "wrong branch result")
        check(clades == required[i], "wrong compulsory clades")

    query = set()
    full = (1 << len(names)) - 1
    if "selected_trees" in info:
        if info["conditions"] or info["exact_membership"]:
            raw = (directory / "conditions.tsv").read_text().splitlines()
            query = {int(x, 16) for x in raw}
            check(len(raw) == len(query) == info["conditions"], "wrong filter count")
            check(all(0 < x < full and x.bit_count() >= 2 for x in query), "improper query")
        selected = 0
        if not info["exact_membership"] or len(query) == len(names) - 2:
            for answer in answers.values():
                if answer and not crossing(answer[0] | query):
                    selected += refinement_count(hierarchy(len(names), [*(query | answer[0]), full]))
        check(info["selected_trees"] == str(selected), "wrong conditional count")
        check(info["samples"] == (info["samples_requested"] if selected else 0), "wrong number of draws")
    draws = info.get("samples", 0)
    if info.get("samples_requested", 0):
        samples = indexed(directory / "samples.tsv")
        scores = indexed(directory / "scores.tsv")
        check(len(samples) == draws == len(scores), "wrong sample count")
        for i, (text, receipt) in enumerate(zip(samples, scores)):
            key = masks(text)
            branch, value = map(int, receipt.split("\t"))
            check(len(key) == len(names) - 2 and value == upper and query <= key, "invalid sample or score")
            check([j for j, req in enumerate(required) if answers[keys[j]] and req <= key] == [branch],
                  "sample not in its unique cover")
            tree = hierarchy(len(names), [*key, full])
            for site, blocks in patterns.items():
                target = len(blocks) - 1 + (site in keys[branch])
                check(costs(tree, blocks) == target, "sample has wrong site cost")
            if not i:
                sample_export(directory / "sample.pb", names, identity, key, upper)
    return draws


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("witness", type=Path)
    parser.add_argument("directories", type=Path, nargs="*")
    args = parser.parse_args()
    names, identity, upper, base, fixed, patterns, weights = data(args.witness)
    answers = {paid: resolve(len(names), patterns, weights, fixed, paid, upper)
               for paid in covers(patterns, weights, upper - base)}
    counts = [answer[1] if answer else 0 for answer in answers.values()]
    check(sum(counts) > 0, "all covers rejected despite an attainable witness")
    # Two distinct paid sets cannot share an optimal tree. Independently
    # check every pair of surviving hierarchies has a crossing edge.
    for left, right in combinations((v[0] for v in answers.values() if v), 2):
        check(any(a & b and a & ~b and b & ~a for a in left for b in right), "overlapping cover families")
    draws = sum(compare(d, args.witness, names, identity, upper, base, patterns, answers, sum(counts))
                for d in args.directories)
    print(json.dumps(dict(baseline=base, minimum_changes=upper, covers=len(answers),
                          optimal_trees=sum(counts), branch_counts=counts, samples_checked=draws)))


if __name__ == "__main__":
    main()
