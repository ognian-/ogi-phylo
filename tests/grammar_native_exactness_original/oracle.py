"""Whole-tree raw Sankoff and exhaustive internal states, without boundary masks."""
from functools import lru_cache
from itertools import product
DNA = "ACGT"
INF = 1 << 20
ASSIGNMENTS = 0

@lru_cache(None)
def sankoff_site(tree, names, column):
    observations = dict(zip(names, column[1:]))
    def costs(node):
        if isinstance(node, str):
            return tuple(0 if b == observations[node] else INF for b in DNA)
        children = tuple(costs(c) for c in node)
        return tuple(sum(min(v[t] + (s != t) for t in range(4)) for v in children)
                     for s in range(4))
    root = costs(tree)
    return min(root[s] + (DNA[s] != column[0]) for s in range(4))

@lru_cache(None)
def assignment_site(tree, names, column):
    """Visit every 4^k assignment and count every tree edge, including fixed UA."""
    global ASSIGNMENTS
    observations = dict(zip(names, column[1:]))
    labels = [DNA.index(column[0])]
    free, edges = [], []
    def add(node):
        index = len(labels)
        if isinstance(node, str):
            labels.append(DNA.index(observations[node]))
        else:
            labels.append(0)
            free.append(index)
            for child in node:
                edges.append((index, add(child)))
        return index
    edges.append((0, add(tree)))
    if len(free) > 8:
        raise ValueError("exhaustive assignment control exceeds eight-internal bound")
    best = len(edges)
    for states in product(range(4), repeat=len(free)):
        ASSIGNMENTS += 1
        for index, state in zip(free, states):
            labels[index] = state
        score = sum(labels[parent] != labels[child] for parent, child in edges)
        best = min(best, score)
    return best

@lru_cache(None)
def whole_total(tree, panel):
    """Raw columns only; no pattern compression and no boundary identity."""
    score = 0
    for column in panel.columns:
        dynamic = sankoff_site(tree, panel.names, column)
        enumerated = assignment_site(tree, panel.names, column)
        if dynamic != enumerated:
            raise AssertionError(("whole-tree oracle disagreement", tree, column, dynamic, enumerated))
        score += dynamic
    return score

def grammar_total(g, panel):
    return min(whole_total(t, panel) for t in g.parses())
