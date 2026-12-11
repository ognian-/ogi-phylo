#!/usr/bin/env python3
"""Bounded exact Steiner decisions for projected unit-change components."""

from collections import defaultdict
from dataclasses import dataclass
from itertools import combinations
from pathlib import Path
import sys

_REPLAY = str(Path(__file__).resolve().parents[2] / "tests/topology_certify")
if _REPLAY not in sys.path:
    sys.path.insert(0, _REPLAY)

from replay import ReplayLimit


@dataclass
class ConnectorTrial:
    budget: int
    catalog: int = 0
    component_edges: int = 0
    connector_edges: int = 0
    tested_pairs: int = 0
    profiles: int = 0
    work: int = 0
    exact_unseen: int | None = None
    complete: bool = False
    excluded: bool = False
    reason: str = "pending"


@dataclass(frozen=True)
class ConnectorBound:
    lower: int
    distinct: int
    components: int
    trials: tuple[ConnectorTrial, ...]
    exact: bool
    reason: str


class VertexLimit(Exception):
    pass


def hamming(first, second):
    difference = first ^ second
    return ((difference | difference >> 1) & 0x5555555555555555).bit_count()


def axes_for(observed, width, work):
    axes = []
    for shift in range(0, 2 * width, 2):
        mask = 3 << shift
        work.take(len(observed))
        states = tuple(sorted({row & mask for row in observed}))
        if len(states) > 1:
            axes.append((mask, states))
    # Mapping every unseen allele at a site to one observed allele preserves
    # terminal labels and cannot increase an edge distance. Constant sites
    # stay fixed throughout the useful search graph.
    return tuple(axes)


def neighbors(row, axes, work):
    for mask, states in axes:
        state = row & mask
        unmarked = row ^ state
        work.take(len(states) - 1)
        for choice in states:
            if choice != state:
                yield unmarked | choice


def observed_components(observed, axes, work):
    groups = []
    owner = {}
    for first in sorted(observed):
        work.take()
        if first in owner:
            continue
        index = len(groups)
        pending = [first]
        owner[first] = index
        for row in pending:
            for other in neighbors(row, axes, work):
                if other in observed and other not in owner:
                    owner[other] = index
                    pending.append(other)
        groups.append(tuple(pending))
    return tuple(groups), owner


def pair_catalog(first, second, axes, spare, observed, catalog, vertex_limit, trial, work):
    changes = []
    for mask, states in axes:
        a = first & mask
        b = second & mask
        work.take()
        if a != b:
            options = ((0, 0), (a ^ b, 0))
            if spare:
                options += tuple((a ^ s, 1) for s in states if s != a and s != b)
            changes.append(options)
        elif spare >= 2:
            changes.append(((0, 0), *((a ^ s, 2) for s in states if s != a)))

    def visit(at, genome, remaining):
        work.take()
        if at == len(changes):
            if genome not in observed and genome not in catalog:
                if len(catalog) == vertex_limit:
                    raise VertexLimit
                catalog.add(genome)
                trial.catalog += 1
            return
        for delta, cost in changes[at]:
            if cost <= remaining:
                visit(at + 1, genome ^ delta, remaining - cost)

    visit(0, first, spare)


def cutoff_catalog(observed, groups, axes, vertex_limit, trial, work):
    # Fix an observed spanning forest by equal-cost exchange in any optimal
    # unit-edge tree, then contract its components. A pruned tree has no
    # unseen leaves. Every unseen vertex has two disjoint arms ending at
    # distinct observed components, so their two distances sum to at most
    # budget + 1. Enumerating all such terminal pairs covers every witness.
    catalog = set()
    lane_mask = sum(mask & -mask for mask, _ in axes)
    for before, after in combinations(groups, 2):
        for first in before:
            for second in after:
                work.take()
                trial.tested_pairs += 1
                changed = first ^ second
                distance = ((changed | changed >> 1) & lane_mask).bit_count()
                spare = trial.budget + 1 - distance
                if spare >= 0:
                    pair_catalog(first, second, axes, spare, observed, catalog, vertex_limit, trial, work)
    return tuple(sorted(catalog))


def contracted_graph(owner, catalog, axes, terminal_count, trial, work):
    count = terminal_count + len(catalog)
    work.take(count)
    slots = {row: index for index, row in enumerate(catalog, terminal_count)}
    edges = [set() for _ in range(count)]
    for index, row in enumerate(catalog, terminal_count):
        for neighbor in neighbors(row, axes, work):
            other = owner.get(neighbor)
            if other is None:
                other = slots.get(neighbor)
                if other is None or other > index:
                    continue
                trial.connector_edges += 1
            elif other in edges[index]:
                continue
            else:
                trial.component_edges += 1
            edges[index].add(other)
            edges[other].add(index)
    return tuple(tuple(sorted(edge)) for edge in edges)


def terminal_connected(edges, terminal_count, work):
    reached = {0}
    pending = [0]
    for node in pending:
        work.take(len(edges[node]))
        for other in edges[node]:
            if other not in reached:
                reached.add(other)
                pending.append(other)
    return all(node in reached for node in range(terminal_count))


def minimum_connectors(edges, terminal_count, limit, trial, work):
    # profiles[S][v] includes v's own cost. Merge subsets at the same vertex,
    # then close the row by shortest paths in the vertex-weighted graph. A
    # minimum tree admits such a split at its first branch from v. Unseen
    # vertices have weight one and contracted observed vertices weight zero.
    outside = limit + 1
    count = len(edges)
    weights = (0,) * terminal_count + (1,) * (count - terminal_count)
    all_terminals = (1 << terminal_count) - 1
    profiles = [None] * (all_terminals + 1)
    for subset in range(1, all_terminals + 1):
        work.take(count)
        cost = bytearray([outside]) * count
        first = subset & -subset
        if first == subset:
            cost[first.bit_length() - 1] = 0
        else:
            left = (subset - 1) & subset
            while left:
                if left & first:
                    work.take(count)
                    for vertex, (a, b, weight) in enumerate(zip(profiles[left], profiles[subset ^ left], weights)):
                        if a != outside and b != outside:
                            maybe = a + b - weight
                            if maybe < cost[vertex]:
                                cost[vertex] = maybe
                left = (left - 1) & subset
        buckets = [[] for _ in range(limit + 1)]
        work.take(count)
        for vertex, value in enumerate(cost):
            if value != outside:
                buckets[value].append(vertex)
        for value, pending in enumerate(buckets):
            for vertex in pending:
                if cost[vertex] != value:
                    continue
                work.take(1 + len(edges[vertex]))
                for other in edges[vertex]:
                    maybe = value + weights[other]
                    if maybe < cost[other]:
                        cost[other] = maybe
                        buckets[maybe].append(other)
        profiles[subset] = cost
        trial.profiles += 1
    result = profiles[all_terminals][0]
    return None if result == outside else result


def decide_connectors(observed, groups, owner, axes, budget, vertex_limit, work):
    trial = ConnectorTrial(budget)
    start = work.left
    try:
        catalog = cutoff_catalog(observed, groups, axes, vertex_limit, trial, work)
        edges = contracted_graph(owner, catalog, axes, len(groups), trial, work)
        if terminal_connected(edges, len(groups), work):
            trial.exact_unseen = minimum_connectors(edges, len(groups), budget, trial, work)
        trial.complete = True
        trial.excluded = trial.exact_unseen is None
        trial.reason = "excluded" if trial.excluded else "attained"
    except VertexLimit:
        trial.reason = "vertex_cap"
    except ReplayLimit:
        trial.reason = "work_cap"
    trial.work = start - work.left
    return trial


def exact_connector_bound(observed, width, starting_lower, work, *, cutoff_steps=2, max_components=8,
                          vertex_limit=12000, max_unseen=6):
    """Strengthen an already verified floor for this unconstrained projection.

    Each completed exclusion spends its proof before raising the sealed
    floor. An interrupted catalog or profile chart retains the last floor.
    """
    count = len(observed)
    if not 0 <= width <= 32 or min(cutoff_steps, vertex_limit, max_unseen) < 0 or max_unseen > 254:
        raise ValueError("invalid projection width or connector allowance")
    if not 0 <= max_components <= 8 or starting_lower < max(0, count - 1):
        raise ValueError("invalid connector component limit or initial floor")
    if any(not 0 <= row < 1 << (2 * width) for row in observed):
        raise ValueError("observed row exceeds packed projection")
    if count <= 1:
        if starting_lower:
            raise ValueError("nonzero floor for a trivial projection")
        return ConnectorBound(0, count, count, (), True, "attained")
    try:
        axes = axes_for(observed, width, work)
        groups, owner = observed_components(observed, axes, work)
    except ReplayLimit:
        return ConnectorBound(starting_lower, count, 0, (), False, "work_cap")
    components = len(groups)
    if components == 1:
        if starting_lower != count - 1:
            raise ValueError("connected projection attains its distinct-genome floor")
        return ConnectorBound(starting_lower, count, components, (), True, "attained")
    if components > max_components:
        return ConnectorBound(starting_lower, count, components, (), False, "component_cap")
    trials = []
    lower = starting_lower
    for _ in range(cutoff_steps):
        budget = lower - count + 1
        if budget > max_unseen:
            return ConnectorBound(lower, count, components, tuple(trials), False, "unseen_cap")
        trial = decide_connectors(observed, groups, owner, axes, budget, vertex_limit, work)
        trials.append(trial)
        if not trial.complete:
            return ConnectorBound(lower, count, components, tuple(trials), False, trial.reason)
        if trial.excluded:
            lower += 1
        else:
            if count - 1 + trial.exact_unseen != lower:
                raise ValueError("found a connector solution below the supplied floor")
            return ConnectorBound(lower, count, components, tuple(trials), True, "attained")
    return ConnectorBound(lower, count, components, tuple(trials), False, "cutoff_cap")
