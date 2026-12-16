"""Fresh donor grammar from the named clades, permitting wholesale subtree substitution."""

from collections import defaultdict
from types import SimpleNamespace

from frontier_actions import require
from reach_policy_language import grammar


def closure(graph, extra=()):
    g = grammar(graph)
    nodes = sorted(
        set(g.rules.values()) | set(extra), key=lambda r: (r[0].bit_count(), r)
    )
    edges = []
    names = {}
    ids = defaultdict(list)
    for i, (clade, parts) in enumerate(nodes):
        ids[clade].append(i)
        names[i] = b"" if parts else g.tips[clade.bit_length() - 1]
    for i, (_, parts) in enumerate(nodes):
        for slot, mask in enumerate(parts):
            require(ids[mask], "empty projected slot")
            edges.extend((i, slot, child, []) for child in ids[mask])
    return SimpleNamespace(names=names, edges=edges, reference=graph.reference)
