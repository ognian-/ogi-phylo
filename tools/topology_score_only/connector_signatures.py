"""Enumerate all projected Hamming graphs that can attain a checked floor."""

from collections import defaultdict
from dataclasses import dataclass

from exact_connectors import (ConnectorTrial, VertexLimit, axes_for, contracted_graph,
                              cutoff_catalog, observed_components)
from replay import ReplayLimit


@dataclass(frozen=True)
class FloorNetworks:
    configurations: tuple[tuple[int, ...], ...]
    complete: bool
    reason: str
    distinct: int
    components: int
    unseen: int
    catalog: int
    prefixes: int
    work: int


class SearchLimit(Exception):
    pass


def bits(mask):
    while mask:
        bit = mask & -mask
        yield bit.bit_length() - 1
        mask ^= bit


def contact_requirements(catalog, graph, components, work):
    ports = [0] * components
    neighbors = [0] * len(catalog)
    contact = [0] * len(catalog)
    candidates = defaultdict(int)
    for index, edges in enumerate(graph[components:]):
        work.take(1 + len(edges))
        for other in edges:
            if other < components:
                contact[index] |= 1 << other
                ports[other] |= 1 << index
            else:
                neighbors[index] |= 1 << (other - components)
        candidates[contact[index]] |= 1 << index

    masks = tuple(mask for mask in candidates if mask)
    missing_count = 1 << components
    # Complete minimum cover of the missing terminals by contact masks. It
    # ignores selected-network connectivity and can only underprice a completion.
    minimum = [0] * missing_count
    for missing in range(1, missing_count):
        first = missing & -missing
        work.take(len(masks))
        minimum[missing] = min((1 + minimum[missing & ~mask] for mask in masks if first & mask),
                               default=components + 1)
    return ports, neighbors, contact, candidates, minimum


def enumerate_networks(catalog, graph, components, unseen, found, census, work, prefix_limit, network_limit):
    ports, neighbors, contact, candidates, minimum = contact_requirements(catalog, graph, components, work)
    all_components = (1 << components) - 1
    root = min(range(components), key=lambda index: (ports[index].bit_count(), index))
    words = (len(catalog) + 63) // 64
    eligible_cache = {}

    def selection_mask(missing, remaining):
        key = missing, remaining
        if key in eligible_cache:
            return eligible_cache[key]
        eligible = 0
        work.take(len(candidates) * (1 + words))
        for touched, rows in candidates.items():
            if minimum[missing & ~touched] < remaining:
                eligible |= rows
        eligible_cache[key] = eligible
        return eligible

    def visit(chosen, chosen_bits, reached, frontier, omitted):
        work.take(1 + words)
        if census[0] == prefix_limit:
            raise SearchLimit("prefix_cap")
        census[0] += 1
        missing = all_components ^ reached
        remaining = unseen - len(chosen)
        if not missing:
            if remaining:
                raise ValueError("a projected network scores below the supplied floor")
            if len(found) == network_limit:
                raise SearchLimit("network_cap")
            found.append(tuple(sorted(catalog[index] for index in chosen)))
            return
        if minimum[missing] > remaining:
            return
        available = frontier & selection_mask(missing, remaining)
        for index in bits(available):
            work.take(1 + words)
            bit = 1 << index
            touched = contact[index]
            new_frontier = neighbors[index]
            for terminal in bits(touched & missing):
                work.take(1 + words)
                new_frontier |= ports[terminal]
            selected = chosen_bits | bit
            # At any prefix, a complete connected solution has a next vertex
            # on its frontier. Follow its first available vertex. Earlier
            # sibling choices are excluded from this branch, so every final
            # connected set is represented once.
            frontier ^= bit
            expanded = (frontier | new_frontier) & ~(omitted | selected)
            visit((*chosen, index), selected, reached | touched, expanded, omitted)
            omitted |= bit

    visit((), 0, 1 << root, ports[root], 0)


def floor_networks(projected, width, floor, work, *, vertex_limit=12000, network_limit=20000,
                   prefix_limit=250000, component_limit=12, unseen_limit=6):
    """Return all connected unseen-genome sets of this verified floor.

    Each set describes the full Hamming graph on the caller's observed
    genomes and these unseen rows. For splits, use the original graph and
    named attachments across all spanning trees and zero-edge refinements.
    A capped result contains individual feasible sets only. Universal claims
    require complete enumeration.
    """
    count = len(projected)
    unseen = floor - count + 1
    if not 1 <= width <= 32 or not count or unseen < 0 or min(vertex_limit, network_limit, prefix_limit,
                                                             component_limit, unseen_limit) < 0:
        raise ValueError("invalid projection or network allowance")
    if component_limit > 12 or unseen_limit > 10:
        raise ValueError("network allowance exceeds the finite search limit")
    names = 0
    for genome, mask in projected.items():
        if not 0 <= genome < 1 << (2 * width) or mask <= 0 or names & mask:
            raise ValueError("invalid genome or repeated named attachment")
        names |= mask

    start = work.left
    found = []
    census = [0]
    group_count = catalog_count = 0
    reason = "complete"
    try:
        if unseen > unseen_limit:
            raise SearchLimit("unseen_cap")
        observed = set(projected)
        axes = axes_for(observed, width, work)
        groups, owner = observed_components(observed, axes, work)
        group_count = len(groups)
        if group_count > component_limit:
            raise SearchLimit("component_cap")
        if group_count == 1:
            if unseen:
                raise ValueError("a connected observed graph attains a smaller floor")
            if not network_limit:
                raise SearchLimit("network_cap")
            found.append(())
        else:
            trial = ConnectorTrial(unseen)
            try:
                catalog = cutoff_catalog(observed, groups, axes, vertex_limit, trial, work)
            finally:
                catalog_count = trial.catalog
            graph = contracted_graph(owner, catalog, axes, group_count, trial, work)
            # At the verified floor, equal-cost inclusion of the observed
            # spanning forests preserves every unseen row. Dropping any
            # unseen leaf after contraction would beat the floor. The radius
            # catalog therefore includes every optimal vertex set, even if a
            # particular topology uses different edges between those rows.
            enumerate_networks(catalog, graph, group_count, unseen, found, census, work,
                               prefix_limit, network_limit)
    except VertexLimit:
        reason = "vertex_cap"
    except ReplayLimit:
        reason = "work_cap"
    except SearchLimit as stop:
        reason = str(stop)
    return FloorNetworks(tuple(sorted(found)), reason == "complete", reason, count, group_count,
                         unseen, catalog_count, census[0], start - work.left)
