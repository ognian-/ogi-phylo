#!/usr/bin/env python3
"""Certified projected-genome floors within cells separated by forced splits."""

import argparse
from collections import defaultdict
from dataclasses import asdict, dataclass
from functools import lru_cache
from itertools import combinations
import json
from pathlib import Path
import sys
import time

from split_proof import Cover, bits, conflict, mandatory_bridges

_REPLAY = str(Path(__file__).resolve().parents[2] / "tests/topology_certify")
if _REPLAY not in sys.path:
    sys.path.insert(0, _REPLAY)

from replay import ReplayLimit, Work
from replay_multiblock import contact_index, cover_possible, connected_with_minimum


@dataclass(frozen=True)
class CellBound:
    distinct: int
    components: int
    connectors: int
    lower: int
    method: str


def unit_neighbors(row, width, work):
    for shift in range(0, 2 * width, 2):
        work.take(3)
        for delta in (1, 2, 3):
            yield row ^ (delta << shift)


def different_sites(a, b):
    changed = a ^ b
    return (changed | (changed >> 1)) & 0x5555555555555555


def groups_at_distance_one(observed, width, work):
    remaining = set(observed)
    components = []
    for seed in sorted(observed):
        work.take()
        if seed not in remaining:
            continue
        remaining.remove(seed)
        group = [seed]
        for row in group:
            for other in unit_neighbors(row, width, work):
                if other in remaining:
                    remaining.remove(other)
                    group.append(other)
        components.append(group)
    return components


def fitch_subset_score(observed, width, work):
    """Exhaustive numerical recurrence on at most five distinct genotypes."""
    sites = 0x5555555555555555 & ((1 << (2 * width)) - 1)
    tips = []
    for row in sorted(observed):
        work.take()
        lo, hi = row & sites, (row >> 1) & sites
        tips.append((sites ^ (lo | hi), lo & ~hi, hi & ~lo, lo & hi))

    @lru_cache(maxsize=None)
    def profiles(subset):
        first = subset & -subset
        if first == subset:
            return {tips[first.bit_length() - 1]: 0}
        rows = {}
        left = (subset - 1) & subset
        while left:
            work.take()
            if left & first:
                right = subset ^ left
                for a, first_score in profiles(left).items():
                    for b, second_score in profiles(right).items():
                        work.take()
                        common = tuple(x & y for x, y in zip(a, b))
                        missing = sites ^ (common[0] | common[1] | common[2] | common[3])
                        merged = tuple(shared | ((x | y) & missing)
                                       for shared, x, y in zip(common, a, b))
                        score = first_score + second_score + missing.bit_count()
                        if merged not in rows or score < rows[merged]:
                            rows[merged] = score
            left = (left - 1) & subset
        return rows

    return min(profiles((1 << len(observed)) - 1).values())


def contact_bound(observed, components, width, work, cover_work, chart_work):
    count = len(components)
    touches = defaultdict(int)
    for index, group in enumerate(components):
        for row in group:
            for neighbor in unit_neighbors(row, width, work):
                if neighbor not in observed:
                    touches[neighbor] |= 1 << index
    catalog = defaultdict(list)
    for row, mask in touches.items():
        work.take()
        catalog[mask].append(row)
    widest = max(map(int.bit_count, catalog))
    floor = (count + widest - 1) // widest
    method = "contact_capacity"
    compatible = [0] * count
    for mask in catalog:
        work.take(mask.bit_count())
        for index in bits(mask):
            compatible[index] |= mask
    blocked = packing = 0
    work.take(count)
    for index in sorted(range(count), key=lambda i: (compatible[i].bit_count(), i)):
        if not blocked >> index & 1:
            blocked |= compatible[index]
            packing += 1
    if packing > floor:
        floor = packing
        method = "contact_packing"

    if count > 16 or not cover_work:
        return floor, method
    allowance = min(cover_work, work.left)
    local = Work(allowance)
    complete = False
    try:
        indexed = contact_index(catalog, count, local)
        while floor < count and not cover_possible(indexed, floor, local):
            floor += 1
            method = "contact_exclusion"
        complete = True
        method = "contact_exact"
    except ReplayLimit:
        pass
    finally:
        work.take(allowance - local.left)
    if complete and chart_work and floor > 1:
        allowance = min(chart_work, work.left)
        local = Work(allowance)
        try:
            if not connected_with_minimum(catalog, indexed, floor, local, width):
                # This cutoff permits no connector that touches zero observed
                # components. The remaining catalog is therefore exhaustive.
                floor += 1
                method = "connector_cutoff"
        except ReplayLimit:
            pass
        finally:
            work.take(allowance - local.left)
    return floor, method


def cell_bound(observed, width, work, *, cover_work=10000, chart_work=10000):
    """Ignore each cell's external attachments and bound its internal edges.

    The caller supplies only the named observations assigned to this cell.
    The fixed-reference genotype is present exactly where its UA rank occurs.
    """
    if not 0 <= width <= 32 or any(not 0 <= row < 1 << (2 * width) for row in observed):
        raise ValueError("invalid packed observed cell")
    work.take(len(observed))
    count = len(observed)
    if count <= 1:
        return CellBound(count, count, 0, 0, "trivial")
    if count <= 5:
        score = fitch_subset_score(observed, width, work)
        return CellBound(count, 0, score - count + 1, score, "small_exact")
    components = groups_at_distance_one(observed, width, work)
    if len(components) == 1:
        return CellBound(count, 1, 0, count - 1, "observed_connected")
    connectors, method = contact_bound(observed, components, width, work, cover_work, chart_work)
    return CellBound(count, len(components), connectors, count - 1 + connectors, method)


def cell_connector_floor(observed, width, work):
    return cell_bound(observed, width, work).lower


def component_distances(components, work):
    count = len(components)
    work.take(count * count)
    distances = [[0] * count for _ in range(count)]
    for i, first in enumerate(components):
        for j in range(i):
            second = components[j]
            shortest = 33
            for a in first:
                for b in second:
                    work.take()
                    shortest = min(shortest, different_sites(a, b).bit_count())
                    if shortest == 2:
                        break
                if shortest == 2:
                    break
            if shortest < 2:
                raise ValueError("different unit components contain adjacent genomes")
            distances[i][j] = distances[j][i] = shortest
    return distances


def exact_three_quotient(components, distances, work):
    # A quotient tree connecting three observed components has either one
    # observed component as its median, or an unseen median vertex with three
    # arms. The former can attach to different genomes in its component.
    minimum = min(sum(row) for row in distances)
    for a in components[0]:
        for b in components[1]:
            shared = different_sites(a, b)
            for c in components[2]:
                work.take()
                ac, bc = different_sites(a, c), different_sites(b, c)
                median_cost = (shared | ac | bc).bit_count() + (shared & ac & bc).bit_count()
                minimum = min(minimum, median_cost)
    return minimum


def disjoint_shells(distances, work, portfolio=False):
    """Each chosen radius needs one unseen genome in every radial shell."""
    count = len(distances)
    work.take(count * count)
    caps = [min(distance for other, distance in enumerate(row) if other != index) - 1
            for index, row in enumerate(distances)]
    descending = sorted(range(count), key=lambda at: (-caps[at], at))
    orders = [descending]
    if portfolio:
        work.take(count * count)
        overlaps = [sum(i != j and distance <= caps[i] + caps[j] for j, distance in enumerate(row))
                    for i, row in enumerate(distances)]
        orders += [list(reversed(descending)),
                   sorted(range(count), key=lambda at: (overlaps[at], -caps[at], at)),
                   sorted(range(count), key=lambda at: (overlaps[at], caps[at], -at))]
        # A first large ball can consume the useful room near every other
        # component. Give each component a chance to establish its radius first.
        if count <= 32:
            work.take(count * count)
            orders += [[head, *(other for other in descending if other != head)] for head in range(count)]
    best = []
    best_value = 0
    for order in orders:
        retained = []
        value = 0
        for index in order:
            work.take(len(retained) + 1)
            cap = min([caps[index], *(distances[index][other] - radius - 1 for other, radius in retained)])
            if cap > 0:
                retained.append((index, cap))
                value += cap
        if value > best_value:
            best, best_value = retained, value
    return best


def projected_metric_bound(observed, width, work, *, triple_work=100000, shell_portfolio=False):
    if len(observed) <= 5:
        value = cell_bound(observed, width, work, cover_work=0, chart_work=0)
        return dict(lower=value.lower, method=value.method, components=value.components, radii=[])
    components = groups_at_distance_one(observed, width, work)
    count = len(components)
    if count == 1:
        return dict(lower=len(observed) - 1, method="observed_connected", components=1, radii=[])
    distances = component_distances(components, work)
    if count == 2:
        # A shortest path joins the two components at independently chosen
        # endpoints, in addition to the spanning forests inside both.
        return dict(lower=len(observed) - 2 + distances[0][1], method="two_component_exact",
                    components=2, radii=[])
    if count == 3 and len(components[0]) * len(components[1]) * len(components[2]) <= min(triple_work, work.left):
        cost = exact_three_quotient(components, distances, work)
        return dict(lower=len(observed) - 3 + cost, method="three_component_exact",
                    components=3, radii=[])
    radii = disjoint_shells(distances, work, shell_portfolio)
    return dict(lower=len(observed) - 1 + sum(radius for _, radius in radii),
                method="disjoint_shells", components=count, radii=radii)


def strengthen_block(block, required, forbidden, cells, work, *, cover_work=10000, chart_work=10000,
                     metric=False, shell_portfolio=False):
    """Return the best floor for one block and a ledger of its disjoint terms."""
    forbidden = set(forbidden)
    removed = tuple((site, mask) for site, split, mask in block.binary
                    if split in forbidden or any(conflict(split, forced) for forced in required))
    mask = 0
    for _, term in removed:
        mask |= term
    records = []
    for label, drop in (("cells", 0), ("binary_residual_cells", mask)):
        if label == "binary_residual_cells" and not drop:
            continue
        terms = []
        for cell in cells:
            work.take(len(block.projected))
            observed = {genome & ~drop for genome, tips in block.projected.items() if tips & cell}
            terms.append(cell_bound(observed, len(block.coordinates), work, cover_work=cover_work,
                                    chart_work=chart_work))
        separate = len(removed) * 2 if drop else 0
        records.append(dict(kind=label, removed=[site for site, _ in removed] if drop else [],
                            separate=separate, floor=separate + sum(term.lower for term in terms),
                            cells=terms))
        if metric:
            work.take(len(block.projected))
            projection = {genome & ~drop for genome in block.projected}
            distance = projected_metric_bound(projection, len(block.coordinates), work,
                                              shell_portfolio=shell_portfolio)
            records.append(dict(kind="projected_metric" if not drop else "binary_residual_metric",
                                removed=[site for site, _ in removed] if drop else [], separate=separate,
                                floor=separate + distance["lower"], metric=distance))
    return max(records, key=lambda row: row["floor"])


def split_projection(block, work):
    groups = {site: [0] * 4 for site in block.coordinates}
    work.take(len(block.coordinates) * len(block.projected))
    for genome, tips in block.projected.items():
        for i, site in enumerate(block.coordinates):
            groups[site][(genome >> (2 * i)) & 3] |= tips
    return {site: tuple((state, tips) for state, tips in enumerate(states) if tips) for site, states in groups.items()}


def without_position(projected, position, work):
    kept = ~(3 << (2 * position))
    result = defaultdict(int)
    work.take(len(projected))
    for genome, tips in projected.items():
        result[genome & kept] |= tips
    return dict(result)


def with_position(projected, groups, position, work):
    shift = 2 * position
    work.take(len(projected) * len(groups))
    return {genome | (state << shift): common for genome, tips in projected.items()
            for state, group in groups if (common := tips & group)}


def merge_projections(left, right, width, work):
    work.take(len(left) * len(right))
    return {a | (b << (2 * width)): common for a, first in left.items()
            for b, second in right.items() if (common := first & second)}


def unconditional_block(projected, width, basis, work):
    observed = set(projected)
    base = cell_bound(observed, width, work, chart_work=2500)
    metric = projected_metric_bound(observed, width, work, shell_portfolio=True)
    lower = max(base.lower, metric["lower"])
    if lower == len(projected) - 1:
        # A tree meeting the distinct count uses only observed genomes.
        # The observed unit graph must be connected and its bridges fix
        # the named split at this floor.
        work.take(len(projected) * width * 4)
        bridges = mandatory_bridges(projected, basis.universe, basis.reference_bit)
    else:
        bridges = ()
    return lower, tuple(sorted(bridges)), dict(contact=base, metric=metric)


def repartition_floor(basis, measured, replacements, work):
    changed = sum(1 << index for index in replacements)
    kept = basis.all_blocks ^ changed
    edges = [row & kept if kept >> index & 1 else 0
             for index, row in enumerate(basis.cover.edges)]
    floor = sum(measured)
    selected = 0
    for index, replacement in replacements.items():
        floor -= measured[index]
        if replacement is not None:
            floor += replacement["floor"]
            selected |= 1 << index
    for index in bits(selected):
        left = replacements[index]["bridge_masks"]
        for other in bits((kept | selected) & ~(1 << index)):
            if other > index and selected >> other & 1:
                continue
            right = replacements[other]["bridge_masks"] if selected >> other & 1 else basis.blocks[other].bridges
            work.take(1 + len(left) * len(right))
            if any(conflict(a, b) for a in left for b in right):
                edges[index] |= 1 << other
                edges[other] |= 1 << index
    # The unchanged vertices keep their old bridge premises. Each changed
    # vertex receives only its independently verified replacement bridges.
    # Cover debits apply to the new partition once, through this graph alone.
    work.take(len(edges) + 1)
    solver = Cover(edges, min(250000, work.left))
    debit, exact = solver.lower(kept | selected)
    # The capped solver can count its first rejected state before falling
    # back to matching. That single state was reserved with the graph.
    work.take(min(solver.states, solver.cap))
    return dict(base=floor, cover=debit, cover_exact=exact, lower=floor + debit)


def check_replacement(left, right, replacements, basis):
    offered = sorted(site for _, sites, _ in replacements for site in sites)
    if offered != sorted((*left.coordinates, *right.coordinates)):
        raise ValueError("replacement changes its original coordinate domain")
    for _, sites, projected in replacements:
        covered = 0
        for group in projected.values():
            if covered & group:
                raise ValueError("replacement repeats a named observation")
            covered |= group
        if covered != basis.universe or not 1 <= len(sites) <= 32:
            raise ValueError("replacement does not cover the pinned observations or packed domain")


def try_repartition(basis, measured, chosen, work, *, per_pair=4, max_trials=120):
    """Screen one swap or merge on a small shortlist, then prove a winner."""
    blocks = [basis.blocks[index] for index in chosen]
    domains = {}
    dropped = {}
    screened = []
    best = None
    proposed = measured_trials = 0
    complete = True
    start = work.left
    try:
        for block in blocks:
            domains.update(split_projection(block, work))
            for at in range(len(block.coordinates)):
                dropped[block.index, at] = without_position(block.projected, at, work)
        for left, right in combinations(blocks, 2):
            promising = []
            for a, site in enumerate(left.coordinates):
                for b, other in enumerate(right.coordinates):
                    x = with_position(dropped[left.index, a], domains[other], a, work)
                    y = with_position(dropped[right.index, b], domains[site], b, work)
                    promising.append((len(x) + len(y) - 2, left.index, right.index, a, b))
                    proposed += 1
            if len(left.coordinates) + len(right.coordinates) <= 32:
                merged = merge_projections(left.projected, right.projected, len(left.coordinates), work)
                promising.append((len(merged) - 1, left.index, right.index, -1, -1))
                proposed += 1
            work.take(len(promising))
            promising.sort(reverse=True)
            screened.extend(promising[:per_pair])
        work.take(len(screened))
        screened.sort(key=lambda row: (row[0] - measured[row[1]] - measured[row[2]], *row[1:]), reverse=True)
        for tuples, i, j, a, b in screened[:max_trials]:
            left, right = basis.blocks[i], basis.blocks[j]
            if a < 0:
                merged = merge_projections(left.projected, right.projected, len(left.coordinates), work)
                candidates = [(i, (*left.coordinates, *right.coordinates), merged)]
            else:
                old, incoming = left.coordinates[a], right.coordinates[b]
                candidates = [
                    (i, (*left.coordinates[:a], incoming, *left.coordinates[a + 1:]),
                     with_position(dropped[i, a], domains[incoming], a, work)),
                    (j, (*right.coordinates[:b], old, *right.coordinates[b + 1:]),
                     with_position(dropped[j, b], domains[old], b, work)),
                ]
            check_replacement(left, right, candidates, basis)
            replacements = {i: None, j: None}
            for index, coordinates, projection in candidates:
                lower, bridges, evidence = unconditional_block(projection, len(coordinates), basis, work)
                replacements[index] = dict(coordinates=coordinates, distinct=len(projection), floor=lower,
                                           bridge_masks=bridges, evidence=evidence)
            result = repartition_floor(basis, measured, replacements, work)
            if result["lower"] > basis.upper:
                raise ValueError("replacement bound exceeds a verified score")
            measured_trials += 1
            result.update(blocks=[i, j], tuple_floor=tuples, replacements=replacements)
            if best is None or result["lower"] > best["lower"]:
                best = result
    except ReplayLimit:
        complete = False
    return dict(chosen=chosen, proposed=proposed, shortlisted=len(screened), measured=measured_trials,
                declared_trials=min(max_trials, len(screened)), work=start - work.left,
                completed=complete, best=best)


def main():
    from near_cutoff import load_near_cutoff

    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("receipt", type=Path)
    parser.add_argument("source", type=Path)
    parser.add_argument("source_splits", type=Path)
    parser.add_argument("--work", type=int, default=25_000_000)
    parser.add_argument("--repartition", action="store_true")
    parser.add_argument("--trial-cap", type=int, default=120)
    args = parser.parse_args()
    if args.work <= 0 or args.trial_cap < 0:
        parser.error("work must be positive and the trial cap nonnegative")
    began = time.monotonic()
    basis = load_near_cutoff(args.receipt, args.source, args.source_splits)
    work = Work(args.work)
    measured = [block.lower for block in basis.blocks]
    upgrades = {}
    projection_complete = True

    def strengthen(block, required, forbidden, cells):
        nonlocal projection_complete
        if not projection_complete:
            return None
        try:
            receipt = strengthen_block(block, required, forbidden, cells, work, metric=True, shell_portfolio=True)
        except ReplayLimit:
            projection_complete = False
            return None
        lower = receipt["floor"]
        if lower > block.lower:
            if block.bridges:
                raise ValueError("an unrestricted metric exceeds the attainable connected-block floor")
            measured[block.index] = lower
            upgrades[block.index] = dict(coordinates=block.coordinates, original=block.lower, **receipt)
        return lower

    proved = basis.floor(strengthen=strengthen, detail=True)
    if proved["lower"] > basis.upper:
        raise ValueError("projected metric exceeds the checked upper score")
    result = dict(pins=basis.pins, upper=basis.upper, base=basis.base, unconditional=proved,
                  upgrades=upgrades, projection_complete=projection_complete,
                  projection_work=args.work - work.left)
    if args.repartition and projection_complete:
        ranked = sorted(upgrades, key=lambda i: (-(measured[i] - basis.blocks[i].lower), i))
        result["repartition"] = try_repartition(basis, measured, sorted(ranked[:10]), work,
                                                max_trials=args.trial_cap)
    result.update(work=args.work - work.left, wall_seconds=time.monotonic() - began)
    print(json.dumps(result, indent=2, default=asdict))


if __name__ == "__main__":
    main()
