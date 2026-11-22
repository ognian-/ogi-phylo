"""Prototype single-unit-cut profile query, separate from the whole-tree oracle.

B is weighted inside cost; M contains inside root argmin masks. D_s enumerates
outside states with the attachment parent fixed to s, excluding the cut edge and
inside tree, retaining the fixed UA edge. H(B,M) = B + min_context sum_pattern
weight * min_s(D_s + [s not in M]). One topology serves every pattern.
"""
from dataclasses import dataclass
from functools import lru_cache
from itertools import product
from model import leaves, single_hole
DNA = "ACGT"

@dataclass(frozen=True)
class Profile:
    base: int
    masks: tuple
    footprint: tuple
    patterns: tuple

@lru_cache(None)
def inside_costs(tree, observations):
    fixed = dict(observations)
    labels, free, edges = [], [], []
    def add(node):
        n = len(labels)
        if isinstance(node, str):
            labels.append(DNA.index(fixed[node]))
        else:
            labels.append(0)
            free.append(n)
            for child in node:
                edges.append((n, add(child)))
        return n
    root = add(tree)
    result = [len(edges) + 1] * 4
    for states in product(range(4), repeat=len(free)):
        for n, state in zip(free, states):
            labels[n] = state
        cost = sum(labels[a] != labels[b] for a, b in edges)
        result[labels[root]] = min(result[labels[root]], cost)
    return tuple(result)

def profile(tree, panel):
    footprint = tuple(sorted(leaves(tree)))
    if len(footprint) != len(set(footprint)) or not set(footprint) <= set(panel.names):
        raise ValueError("inside profile needs distinct fixed named observations")
    base, masks = 0, []
    for column, weight in panel.patterns:
        costs = inside_costs(tree, tuple(sorted(panel.observed(column).items())))
        minimum = min(costs)
        base += weight * minimum
        masks.append(sum(1 << s for s, cost in enumerate(costs) if cost == minimum))
    return Profile(base, tuple(masks), footprint, panel.patterns)

@lru_cache(None)
def outside_costs(context, names, column, region_type):
    single_hole(context, region_type, names)
    observed = dict(zip(names, column[1:]))
    labels, free, edges = [DNA.index(column[0])], [], []
    attachment = None
    def add(node):
        nonlocal attachment
        n = len(labels)
        if isinstance(node, str):
            labels.append(DNA.index(observed[node]))
        else:
            labels.append(0)
            free.append(n)
            for child in node:
                if child == "$R":
                    attachment = n
                else:
                    edges.append((n, add(child)))
        return n
    edges.append((0, add(context)))
    result = [len(edges) + 1] * 4
    for states in product(range(4), repeat=len(free)):
        for n, state in zip(free, states):
            labels[n] = state
        score = sum(labels[a] != labels[b] for a, b in edges)
        result[labels[attachment]] = min(result[labels[attachment]], score)
    return tuple(result)

def context_contributions(p, context, panel):
    if p.patterns != panel.patterns or len(p.masks) != len(panel.patterns):
        raise ValueError("profile/pattern mismatch")
    return tuple(weight * min(cost + (not (mask & (1 << s)))
                              for s, cost in enumerate(outside_costs(context, panel.names, column, p.footprint)))
                 for (column, weight), mask in zip(panel.patterns, p.masks))

def query(p, contexts, panel):
    if not contexts:
        raise ValueError("no known outside context")
    return p.base + min(sum(context_contributions(p, c, panel)) for c in contexts)

def relaxed_lower_bound(p, contexts, panel):
    rows = tuple(context_contributions(p, c, panel) for c in contexts)
    if not rows:
        raise ValueError("no outside contexts")
    return p.base + sum(min(column) for column in zip(*rows))

@dataclass(frozen=True)
class CompactOutside:
    """One coherent topology's weighted C and pattern argmin-state masks S."""
    base: int
    masks: tuple
    footprint: tuple
    patterns: tuple

@lru_cache(None)
def compact_outside(context, panel, region_type):
    """Normalize the raw conditional D_s table, retaining exactly (C,S)."""
    base, masks = 0, []
    single_hole(context, region_type, panel.names)
    for column, weight in panel.patterns:
        costs = outside_costs(context, panel.names, column, region_type)
        minimum = min(costs)
        base += weight * minimum
        masks.append(sum(1 << s for s, cost in enumerate(costs) if cost == minimum))
    return CompactOutside(base, tuple(masks), tuple(sorted(region_type)), panel.patterns)

def compact_context_score(p, outside, panel):
    """B+C+sum_p w_p [M_p intersection S_p is empty], for one context."""
    if p.patterns != panel.patterns or outside.patterns != panel.patterns or p.footprint != outside.footprint:
        raise ValueError("compact outside/inside type or pattern mismatch")
    if len(p.masks) != len(outside.masks) or len(p.masks) != len(panel.patterns):
        raise ValueError("compact outside/inside mask count mismatch")
    return p.base + outside.base + sum(weight * (not (inside_mask & outside_mask))
                                      for (_, weight), inside_mask, outside_mask
                                      in zip(panel.patterns, p.masks, outside.masks))

def compact_query(p, contexts, panel):
    """Choose a coherent (C,S-vector) after its complete weighted pattern sum."""
    if not contexts:
        raise ValueError("no known outside context")
    return min(compact_context_score(p, compact_outside(c, panel, p.footprint), panel)
               for c in contexts)
