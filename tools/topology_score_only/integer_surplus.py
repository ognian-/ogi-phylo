"""Solve a frozen disjoint-block surplus model with exact arithmetic.

Each block has a nonnegative integer surplus above its checked intrinsic
floor. A rank constrains the sum from two blocks. A threshold clause requires
at least one of its one or two terms. Each such row is a necessary condition
from an upstream proof. This tool verifies the arithmetic of the supplied
model, whose input provenance is checked separately.
"""

import argparse
from collections import Counter
from functools import lru_cache
from hashlib import sha256
import json
from pathlib import Path
import sys
import time

from split_proof import bits


class Stopped(Exception):
    pass


def check_model(model, *, with_scores=False):
    floors = model['floors']
    if not isinstance(floors, (list, tuple)) or any(type(value) is not int or value < 0 for value in floors):
        raise ValueError('invalid intrinsic block floors')
    count = len(floors)
    for i, j, rank in model['ranks']:
        if (type(i) is not int or type(j) is not int or not 0 <= i < j < count or
                type(rank) is not int or rank < 1):
            raise ValueError('invalid pair incidence rank')
    for clause in model['clauses']:
        if not 1 <= len(clause) <= 2 or len({i for i, _ in clause}) != len(clause):
            raise ValueError('threshold clauses require one or two different blocks')
        if any(type(i) is not int or not 0 <= i < count or type(threshold) is not int or threshold < 1
               for i, threshold in clause):
            raise ValueError('invalid block threshold')
    if with_scores:
        base, incoming, upper = (model[key] for key in ('intrinsic_floor', 'incoming', 'checked_upper'))
        if (any(type(value) is not int for value in (base, incoming, upper)) or base != sum(floors) or
                not 0 <= incoming <= upper or not base <= upper or not isinstance(model['dataset'], str)):
            raise ValueError('invalid frozen model score scope')


def caps(model):
    """Return the saturation point beyond which no row changes truth value."""
    maxima = [0] * len(model['floors'])
    for i, j, rank in model['ranks']:
        maxima[i] = max(maxima[i], rank)
        maxima[j] = max(maxima[j], rank)
    for clause in model['clauses']:
        for i, threshold in clause:
            maxima[i] = max(maxima[i], threshold)
    return maxima


def validate(model, allocation):
    return (isinstance(allocation, (tuple, list)) and len(allocation) == len(model['floors']) and
            all(type(value) is int and value >= 0 for value in allocation) and
            all(allocation[i] + allocation[j] >= rank for i, j, rank in model['ranks']) and
            all(any(allocation[i] >= threshold for i, threshold in clause) for clause in model['clauses']))


class Flow:
    def __init__(self, count):
        self.edges = [[] for _ in range(count)]
        self.source = []
        self.target = []
        self.capacity = []
        self.initial = []

    def add(self, first, last, capacity):
        index = len(self.capacity)
        self.edges[first].append(index)
        self.edges[last].append(index + 1)
        self.source.extend((first, last))
        self.target.extend((last, first))
        self.capacity.extend((capacity, 0))
        self.initial.append(capacity)

    def solve(self, source, sink):
        edges, target, capacity = self.edges, self.target, self.capacity
        total = 0
        while True:
            level = [-1] * len(edges)
            level[source] = 0
            ready = [source]
            for i in ready:
                for arc in edges[i]:
                    j = target[arc]
                    if capacity[arc] and level[j] < 0:
                        level[j] = level[i] + 1
                        ready.append(j)
            if level[sink] < 0:
                break
            cursor = [0] * len(edges)

            def send(i, upper):
                if i == sink:
                    return upper
                while cursor[i] < len(edges[i]):
                    arc = edges[i][cursor[i]]
                    j = target[arc]
                    if capacity[arc] and level[j] == level[i] + 1:
                        amount = send(j, min(upper, capacity[arc]))
                        if amount:
                            capacity[arc] -= amount
                            capacity[arc ^ 1] += amount
                            return amount
                    cursor[i] += 1
                return 0

            while amount := send(source, len(edges)):
                total += amount
        side = tuple(distance >= 0 for distance in level)
        # Check both certificates independently of the augmenting-path decisions.
        balances = [0] * len(edges)
        cut = 0
        for pair, before in enumerate(self.initial):
            arc = pair * 2
            i, j = self.source[arc], target[arc]
            amount = before - capacity[arc]
            if not 0 <= amount <= before:
                raise ValueError('infeasible integer flow')
            balances[i] -= amount
            balances[j] += amount
            if side[i] and not side[j]:
                cut += before
        if cut != total or balances[source] != -total or balances[sink] != total or any(
                value for i, value in enumerate(balances) if i not in (source, sink)):
            raise ValueError('integer max-flow/min-cut certificates disagree')
        return total, side


class UnitCover:
    def __init__(self, adjacency, meter, cap):
        self.adjacency = adjacency
        self.meter = meter
        self.limit = cap
        self.cache = lru_cache(maxsize=40000)(self.cover)
        self.states = 0

    def cover(self, vertices):
        self.states += 1
        self.meter['cover_states'] += 1
        if self.states > self.limit:
            raise Stopped('unit_cover_cap')
        paid = 0
        while vertices:
            v = None
            max_degree = 0
            erased = 0
            forced = 0
            for i in bits(vertices):
                nearby = self.adjacency[i] & vertices
                degree = nearby.bit_count()
                if not degree:
                    erased |= 1 << i
                elif degree == 1:
                    forced = nearby
                    break
                elif degree > max_degree:
                    max_degree, v = degree, i
            vertices &= ~erased
            if forced:
                paid |= forced
                vertices &= ~forced
                continue
            if v is None:
                return paid
            together = 0
            frontier = 1 << v
            while frontier:
                together |= frontier
                reachable = 0
                for i in bits(frontier):
                    reachable |= self.adjacency[i]
                frontier = reachable & vertices & ~together
            if together != vertices:
                return paid | self.cache(together) | self.cache(vertices & ~together)
            neighbors = self.adjacency[v] & vertices
            include = (1 << v) | self.cache(vertices & ~(1 << v))
            exclude = neighbors | self.cache(vertices & ~neighbors & ~(1 << v))
            return paid | min((include, exclude), key=lambda mask: (mask.bit_count(), mask))
        return paid

    def bound(self, vertices):
        try:
            chosen = self.cache(vertices)
            return chosen.bit_count(), chosen
        except Stopped:
            pending = vertices
            count = 0
            for i in bits(vertices):
                point = 1 << i
                if not pending & point:
                    continue
                related = self.adjacency[i] & pending
                if related:
                    count += 1
                    pending &= ~(point | (related & -related))
            return count, None


def threshold_relaxation(edges, heights, meter, *, retain_residual=False):
    """Solve the exact doubled cut relaxation, returning twice every LP value."""
    offsets = [0]
    for height in heights:
        offsets.append(offsets[-1] + height)
    count = offsets[-1]
    source, sink = 2 * count, 2 * count + 1
    flow = Flow(sink + 1)
    infinity = 2 * count + 1
    for node in range(count):
        flow.add(node, sink, 1)
        flow.add(source, node + count, 1)
    for block, height in enumerate(heights):
        for k in range(1, height):
            low = offsets[block] + k - 1
            high = low + 1
            flow.add(high, low, infinity)
            flow.add(low + count, high + count, infinity)
    degrees = [0] * count
    for i, a, j, b in edges:
        left, right = offsets[i] + a - 1, offsets[j] + b - 1
        flow.add(left + count, right, infinity)
        flow.add(right + count, left, infinity)
        degrees[left] += 1
        degrees[right] += 1
    value, side = flow.solve(source, sink)
    doubled = tuple(int(side[node]) + int(not side[node + count]) for node in range(count))
    if value != sum(doubled):
        raise ValueError('relaxation projection expense changed')
    for i, a, j, b in edges:
        if doubled[offsets[i] + a - 1] + doubled[offsets[j] + b - 1] < 2:
            raise ValueError('relaxation failed a threshold edge')
    for i, height in enumerate(heights):
        row = doubled[offsets[i]:offsets[i] + height]
        if any(left < right for left, right in zip(row, row[1:])):
            raise ValueError('relaxation failed a prefix chain')
    meter['flow_calls'] += 1
    meter['flow_arcs'] += len(flow.initial)
    result = (value, doubled, offsets, degrees)
    return (*result, flow) if retain_residual else result


class Search:
    def __init__(self, model, target, node_limit, cover_cap):
        self.model, self.target, self.node_limit, self.cover_cap = model, target, node_limit, cover_cap
        self.ranks = tuple(map(tuple, model['ranks']))
        self.clauses = tuple(tuple(sorted(map(tuple, row))) for row in model['clauses'])
        self.stats = Counter()
        self.root_bounds = {}
        self.digest = sha256()
        self.open = False

    def event(self, *row):
        self.digest.update((json.dumps(row, separators=(',', ':')) + '\n').encode('ascii'))

    def propagate(self, low, high):
        target = self.target
        while True:
            self.stats['propagation_rounds'] += 1
            spent = sum(low)
            room = target - spent
            if room < 0 or any(a > b for a, b in zip(low, high)):
                return None
            high = [min(b, a + room) for a, b in zip(low, high)]
            new = low.copy()
            for i, j, rank in self.ranks:
                if high[i] + high[j] < rank:
                    return None
                new[i] = max(new[i], rank - high[j])
                new[j] = max(new[j], rank - high[i])
            for clause in self.clauses:
                if any(low[i] >= threshold for i, threshold in clause):
                    continue
                options = [(i, threshold) for i, threshold in clause if high[i] >= threshold]
                if not options:
                    return None
                if len(options) == 1:
                    i, threshold = options[0]
                    new[i] = max(new[i], threshold)
            if new == low:
                return low, high
            low = new

    def remaining(self, low):
        edges = set()
        pairs = {}
        count = len(low)
        heights = [0] * count
        adjacency = [0] * count

        def offer(i, a, j, b):
            if i > j:
                i, a, j, b = j, b, i, a
            edges.add((i, a, j, b))
            heights[i] = max(heights[i], a)
            heights[j] = max(heights[j], b)
            adjacency[i] |= 1 << j
            adjacency[j] |= 1 << i

        for i, j, rank in self.ranks:
            residue = rank - low[i] - low[j]
            if residue > 0:
                pairs[i, j] = max(pairs.get((i, j), 0), residue)
                for a in range(1, residue + 1):
                    offer(i, a, j, residue + 1 - a)
        for clause in self.clauses:
            if any(low[i] >= threshold for i, threshold in clause):
                continue
            (i, a), (j, b) = clause
            offer(i, a - low[i], j, b - low[j])
            pairs[i, j] = max(pairs.get((i, j), 0), min(a - low[i], b - low[j]))
        return sorted(edges), heights, adjacency, [(i, j, value) for (i, j), value in pairs.items() if value > 1]

    def packing_bound(self, ranked, unit, active, adjacency):
        order = sorted(ranked, key=lambda row: (-row[2], (adjacency[row[0]] | adjacency[row[1]]).bit_count(), row[0], row[1]))
        result = 0
        for mode in (0, 1, 2):
            occupied = debit = 0
            ranking = order if mode < 2 else sorted(order, key=lambda row: (
                -3 * row[2] + (adjacency[row[0]] | adjacency[row[1]]).bit_count(), -row[2], row[0], row[1]))
            for i, j, value in ranking:
                if mode == 1 and value < 3:
                    continue
                ends = (1 << i) | (1 << j)
                if not ends & occupied:
                    occupied |= ends
                    debit += value
            if occupied:
                residue, _ = unit.bound(active & ~occupied)
                result = max(result, debit + residue)
        return result

    def step(self, low, high, depth=0):
        self.stats['nodes'] += 1
        if self.stats['nodes'] > self.node_limit:
            self.open = True
            return None
        self.stats['maximum_depth'] = max(depth, self.stats['maximum_depth'])
        bounded = self.propagate(low, high)
        if bounded is None:
            self.stats['propagation_prunes'] += 1
            self.event('arithmetic', depth)
            return None
        low, high = bounded
        spent = sum(low)
        edges, heights, adjacency, ranked = self.remaining(low)
        if not edges:
            if not validate(self.model, low) or spent > self.target:
                raise ValueError('accepted allocation violates exact proof model')
            self.stats['allocations'] += 1
            self.event('allocate', depth, spent)
            return low
        if any(a > b - c for a, b, c in zip(heights, high, low)):
            raise ValueError('threshold layer exceeds propagated bound')
        active = sum(1 << i for i, row in enumerate(adjacency) if row)
        unit = UnitCover(adjacency, self.stats, self.cover_cap)
        unit_floor, chosen = unit.bound(active)
        packed = self.packing_bound(ranked, unit, active, adjacency) if ranked and depth < 8 else 0
        if not depth:
            self.root_bounds.update(propagated=spent, unit=spent + unit_floor, rank_packing=spent + packed)
        if spent + max(unit_floor, packed) > self.target:
            self.stats['cover_prunes'] += 1
            self.event('cover', depth, spent, unit_floor, packed)
            return None
        if chosen is not None and max(heights) == 1:
            allocation = [a + ((chosen >> i) & 1) for i, a in enumerate(low)]
            if not validate(self.model, allocation) or sum(allocation) > self.target:
                raise ValueError('unit allocation violates frozen constraint')
            self.stats['unit_allocations'] += 1
            self.event('unit_allocate', depth, sum(allocation))
            return allocation
        value, layers, offsets, degrees = threshold_relaxation(edges, heights, self.stats)
        floor = spent + (value + 1) // 2
        if not depth:
            self.root_bounds['threshold_flow_twice'] = 2 * spent + value
        if floor > self.target:
            self.stats['relaxation_prunes'] += 1
            self.event('flow', depth, spent, value)
            return None
        new_low, new_high = low.copy(), high.copy()
        branch = None
        strength = (-1, -1, -1, -1)
        for i, height in enumerate(heights):
            row = layers[offsets[i]:offsets[i] + height]
            fixed = row.count(2)
            new_low[i] += fixed
            new_high[i] = low[i] + fixed + row.count(1)
            for k, price in enumerate(row, start=1):
                if price == 1:
                    degree = degrees[offsets[i] + k - 1]
                    weight = (degree, adjacency[i].bit_count(), -abs(2 * k - height - 1), -i)
                    if weight > strength:
                        branch, strength = (i, low[i] + k), weight
        if branch is None:
            if not validate(self.model, new_low) or sum(new_low) > self.target:
                raise ValueError('integral flow allocation violates exact constraints')
            self.stats['flow_allocations'] += 1
            self.event('flow_allocate', depth, sum(new_low))
            return new_low
        # Prefix/edge half-integral persistency: an incumbent z can be edited
        # to agree with every integral y* coordinate without a cost increase.
        # Otherwise y*+(z-z')/2 would still satisfy chains and ORs with less LP cost.
        i, threshold = branch
        if not new_low[i] < threshold <= new_high[i]:
            raise ValueError('branch is not exhaustive on a half-integral threshold')
        self.stats['persisted_true'] += sum(b - a for a, b in zip(low, new_low))
        self.stats['persisted_false'] += sum(b - a for a, b in zip(new_high, high))
        self.stats['branches'] += 1
        self.event('branch', depth, i, threshold, spent, value)
        first_low = new_low.copy()
        first_low[i] = threshold
        result = self.step(first_low, new_high, depth + 1)
        if result is not None or self.open:
            return result
        second_high = new_high.copy()
        second_high[i] = threshold - 1
        return self.step(new_low, second_high, depth + 1)


def search(model, budget, node_limit=600, cover_cap=1200):
    """Return allocation/excluded/node_cap and an exact replay trace digest."""
    check_model(model)
    if type(budget) is not int or any(type(value) is not int or value < 0 for value in (node_limit, cover_cap)):
        raise ValueError('integer budget and nonnegative search limits required')
    solver = Search(model, budget, node_limit, cover_cap)
    allocation = solver.step([0] * len(model['floors']), caps(model))
    status = 'allocation' if allocation is not None else 'node_cap' if solver.open else 'excluded'
    return dict(status=status, budget=budget, allocation=allocation,
                nodes=node_limit, cover_cap=cover_cap, stats=dict(solver.stats), root_bounds=solver.root_bounds,
                search_sha256=solver.digest.hexdigest())


def run(model, candidate, node_limit, cover_cap):
    check_model(model, with_scores=True)
    if not validate(model, candidate):
        raise ValueError('proposal allocation does not satisfy direct constraints')
    target = model['incoming'] - model['intrinsic_floor']
    while True:
        cutoff = sum(candidate) - 1
        proof = search(model, cutoff, node_limit, cover_cap)
        if proof['status'] != 'allocation':
            break
        candidate = proof['allocation']
    score = sum(candidate) + model['intrinsic_floor']
    known = model['incoming']
    bounds = proof['root_bounds']
    modeled_lower = score if proof['status'] == 'excluded' else model['intrinsic_floor'] + max(
        bounds.get('unit', 0), bounds.get('rank_packing', 0), (bounds.get('threshold_flow_twice', 0) + 1) // 2)
    at_cutoff = candidate if score <= known else None
    if at_cutoff is None and proof['status'] != 'excluded':
        decision = search(model, target, node_limit, cover_cap)
        at_cutoff = decision['allocation']
    else:
        decision = dict(status='allocation' if at_cutoff is not None else 'excluded', budget=target,
                        inherited_optimal_proof=at_cutoff is None)
    if max(known, modeled_lower) > model['checked_upper']:
        raise ValueError('modeled lower exceeds the frozen checked upper')
    return dict(kind='exact_frozen_block_surplus_cutoff_v1', dataset=model['dataset'], intrinsic_floor=model['intrinsic_floor'],
                inherited_floor=known, verified_upper=model['checked_upper'], global_lower=max(known, modeled_lower),
                modeled_lower=modeled_lower, modeled_allocation_score=score, candidate=candidate, model_minimum_proof=proof,
                incoming_cutoff_decision=decision, incoming_cutoff_allocation=at_cutoff,
                allocation_is_model_only=True)


def replay(model_bytes, saved):
    identity = sha256(model_bytes).hexdigest()
    if saved.get('model_sha256') != identity:
        raise ValueError('integer proof refers to a different frozen model')
    config = saved['options']
    result = run(json.loads(model_bytes), saved['candidate'], **config)
    result.update(model_sha256=identity, options=config)
    recorded = {key: value for key, value in saved.items() if key != 'wall_seconds'}
    if json.dumps(result, sort_keys=True) != json.dumps(recorded, sort_keys=True):
        raise ValueError('integer proof differs after cold replay')
    return result


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('model', type=Path, help='path to the frozen block-surplus model JSON')
    parser.add_argument('--candidate', type=Path, help='optional allocation array or object with an allocation field')
    parser.add_argument('--nodes', default=1600, type=int)
    parser.add_argument('--cover-cap', default=1200, type=int)
    mode = parser.add_mutually_exclusive_group()
    mode.add_argument('--output', type=Path, help='write proof JSON to this path (default is stdout)')
    mode.add_argument('--verify', type=Path, help='cold-replay this proof JSON without an external solver')
    args = parser.parse_args()
    started = time.monotonic()
    model_bytes = args.model.read_bytes()
    if args.verify:
        if args.candidate:
            parser.error('--candidate supplies a new allocation and cannot be used with --verify')
        result = replay(model_bytes, json.loads(args.verify.read_bytes()))
        print(json.dumps(dict(verified=True, dataset=result['dataset'], model_lower=result['modeled_lower'],
                              model_allocation=result['modeled_allocation_score'], lower=result['global_lower'],
                              upper=result['verified_upper'], status=result['model_minimum_proof']['status'])))
        return
    model = json.loads(model_bytes)
    check_model(model, with_scores=True)
    config = dict(node_limit=args.nodes, cover_cap=args.cover_cap)
    if args.candidate:
        candidate = json.loads(args.candidate.read_bytes())
        if isinstance(candidate, dict):
            candidate = candidate['allocation']
    else:
        budget = model['incoming'] - model['intrinsic_floor']
        first = search(model, budget, **config)
        candidate = first['allocation'] if first['allocation'] is not None else caps(model)
    result = run(model, candidate, **config)
    result.update(model_sha256=sha256(model_bytes).hexdigest(), options=config,
                  wall_seconds=round(time.monotonic() - started, 3))
    document = json.dumps(result, indent=2, sort_keys=True) + '\n'
    if args.output:
        args.output.write_text(document)
    else:
        print(document, end='')


if __name__ == '__main__':
    sys.setrecursionlimit(10000)
    main()
