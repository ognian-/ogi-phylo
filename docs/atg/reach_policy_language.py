"""Count distinct rooted named topologies added by a neutral physical admission.

Merge physical alternatives only after intersecting their compatibility masks
across every child slot. This preserves sibling correlations through aliases.
The counts describe the stored topology language and give no score bound.
"""

from collections import defaultdict
from dataclasses import dataclass
from graphlib import TopologicalSorter
from math import prod

from frontier_actions import require

UA = -1


@dataclass
class Grammar:
    tips: tuple
    root: int
    rules: dict
    slots: dict
    edges: set
    paths: int


def grammar(graph):
    children = {v: defaultdict(list) for v in graph.names}
    parents = set()
    for parent, slot, child, _ in graph.edges:
        require(
            parent in children and child in children and parent != child,
            "malformed DAG",
        )
        children[parent][slot].append(child)
        parents.add(child)
    [root] = set(children) - parents
    leaves = {v: graph.names[v] for v, kids in children.items() if not kids}
    tips = tuple(sorted(leaves.values()))
    require(
        tips and len(set(tips)) == len(tips) and all(tips), "unnamed or repeated leaf"
    )
    rank = {name: 1 << i for i, name in enumerate(tips)}
    order = TopologicalSorter(
        {v: [c for row in kids.values() for c in row] for v, kids in children.items()}
    ).static_order()
    rules = {}
    slots = {}
    ways = {}
    for v in order:
        if v in leaves:
            rules[v] = (rank[leaves[v]], ())
            slots[v] = {}
            ways[v] = 1
            continue
        union = 0
        parts = {}
        for alternatives in children[v].values():
            [mask] = {rules[c][0] for c in alternatives}
            require(mask > 0 and not (mask & union), "overlapping named slots")
            union |= mask
            parts[mask] = frozenset(alternatives)
            require(len(parts[mask]) == len(alternatives), "duplicate physical choice")
        if v == root:
            require(
                len(parts) == 1 and union == (1 << len(tips)) - 1, "root or coverage"
            )
            union = UA
        else:
            require(len(parts) > 1, "unary internal node")
        slots[v] = parts
        rules[v] = (union, tuple(sorted(parts)))
        ways[v] = prod(sum(ways[c] for c in choices) for choices in parts.values())
    edges = {(rules[p], rules[c]) for p, _, c, _ in graph.edges}
    return Grammar(tips, root, rules, slots, edges, ways[root])


def language(graphs, cap=2_000_000):
    """Map the exact subset of owners admitting each shape to its multiplicity."""
    require(
        graphs and all(g.tips == graphs[0].tips for g in graphs),
        "different named leaves",
    )
    rows = defaultdict(lambda: defaultdict(list))
    for i, g in enumerate(graphs):
        for v, (mask, parts) in g.rules.items():
            rows[mask][parts].append((i, v))
    tables = {}
    stats = {"products": 0, "max_classes": 0, "max_aliases": 0}
    order = sorted(rows.keys() - {UA}, key=int.bit_count) + [UA]
    for mask in order:
        total = defaultdict(int)
        for parts, nodes in rows[mask].items():
            stats["max_aliases"] = max(stats["max_aliases"], len(nodes))
            outcomes = {frozenset(nodes): 1}
            for slot in parts:
                # A child class is usable once under a node if ANY of its
                # aliases are among that slot's actual physical alternatives.
                available = defaultdict(int)
                for child_class, weight in tables[slot].items():
                    support = frozenset(
                        (i, v)
                        for i, v in nodes
                        if any((i, c) in child_class for c in graphs[i].slots[v][slot])
                    )
                    if support:
                        available[support] += weight
                stats["products"] += len(outcomes) * len(available)
                require(
                    stats["products"] <= cap, "explicit support product cap reached"
                )
                joint = defaultdict(int)
                for left, u in outcomes.items():
                    for right, w in available.items():
                        feasible = left & right
                        if feasible:
                            joint[feasible] += u * w
                outcomes = joint
            for support, count in outcomes.items():
                total[support] += count
        require(total, "empty sublanguage")
        stats["max_classes"] = max(stats["max_classes"], len(total))
        tables[mask] = total
    counts = {frozenset(i for i, _ in cls): n for cls, n in tables[UA].items()}
    require(sum(counts.values()) == sum(tables[UA].values()), "ambiguous root")
    require(
        all(
            0 < sum(n for cls, n in counts.items() if i in cls) <= g.paths
            for i, g in enumerate(graphs)
        ),
        "invalid named path count",
    )
    return counts, stats


def compare(graphs, offer_sets):
    """The first three indices are initial, regional and releasing grammars."""
    counts, stats = language(graphs)
    result = []
    initial = graphs[0]
    for idx, donors in enumerate(offer_sets, 1):
        right = graphs[idx]
        retained = sum(
            n for owners, n in counts.items() if 0 in owners and idx in owners
        )
        prior = sum(n for owners, n in counts.items() if 0 in owners)
        new = sum(
            n for owners, n in counts.items() if 0 not in owners and idx in owners
        )
        overlap = sum(
            n for owners, n in counts.items() if 0 not in owners and {1, 2} <= owners
        )
        direct = sum(
            n
            for owners, n in counts.items()
            if 0 not in owners and idx in owners and donors & owners
        )
        require(
            retained == prior and direct <= len(donors) and direct <= new,
            "lost an existing topology or ambiguous donor",
        )
        require(
            all(
                graphs[d].paths == 1 and all(idx in s for s in counts if d in s)
                for d in donors
            ),
            "unavailable admitted tree",
        )
        prior_rules = set(initial.rules.values())
        later_rules = set(right.rules.values())
        prior_clades = {c for c, _ in prior_rules}
        later_clades = {c for c, _ in later_rules}
        result.append(
            {
                "before": prior,
                "after": retained + new,
                "added": new,
                "common_added": overlap,
                "added_direct": direct,
                "added_other": new - direct,
                "physical_before": initial.paths,
                "physical_after": right.paths,
                "new_clades": len(later_clades - prior_clades),
                "new_rules": len(later_rules - prior_rules),
                "new_incidences": len(right.edges - initial.edges),
                "old_rule_connections": sum(
                    a in prior_rules and b in prior_rules
                    for a, b in right.edges - initial.edges
                ),
                **stats,
            }
        )
    return result
