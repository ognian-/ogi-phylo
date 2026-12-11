"""Reprice a checked native cutoff using doubled residual-flow bounds.

A cut's capacity is the maximum flow value plus its outgoing residual
capacity. Threshold assignments that require more residual capacity than
the cutoff permits give lower or upper bounds on paid original blocks.
Clade implications and their repricing remain specific to that cutoff.
"""

import argparse
from collections import Counter
from itertools import combinations
import json
from pathlib import Path
import resource
import sys

replay_directory = str(Path(__file__).resolve().parents[2] / 'tests/topology_certify')
if replay_directory not in sys.path:
    sys.path.insert(0, replay_directory)

from integer_surplus import Search, caps, threshold_relaxation
from laminar_budget_cases import singleton_floors
from laminar_cutoff_continue import fresh_native, LIMITS
from replay import Work, ReplayLimit
from split_proof import conflict


def closure(graph, seeds, work):
    reached = set(seeds)
    queue = list(seeds)
    for vertex in queue:
        work.take(1 + len(graph[vertex]))
        for other in graph[vertex]:
            if other not in reached:
                reached.add(other)
                queue.append(other)
    return sum(1 << vertex for vertex in reached)


def capped_residual_flow(flow, sources, sinks, limit, work):
    """Certify a restricted cut toll above limit with at most limit + 1 routes."""
    if any(source in sinks for source in sources):
        raise ValueError('Restricted flow sides must be disjoint')
    repairs, paths = {}, []
    missing = -1
    sent = 0
    while sent <= limit:
        work.take(len(flow.edges))
        trail = [missing] * len(flow.edges)
        queue = list(sources)
        for root in sources:
            trail[root] = -2
        found = None
        for vertex in queue:
            if vertex in sinks:
                found = vertex
                break
            work.take(1 + len(flow.edges[vertex]))
            for arc in flow.edges[vertex]:
                to = flow.target[arc]
                if trail[to] == missing and flow.capacity[arc] + repairs.get(arc, 0) > 0:
                    trail[to] = arc
                    queue.append(to)
        if found is None:
            return None
        chosen, amount = [], limit + 1
        while trail[found] >= 0:
            work.take()
            arc = trail[found]
            chosen.append(arc)
            amount = min(amount, flow.capacity[arc] + repairs.get(arc, 0))
            found = flow.source[arc]
        for arc in chosen:
            repairs[arc] = repairs.get(arc, 0) - amount
            reverse = arc ^ 1
            repairs[reverse] = repairs.get(reverse, 0) + amount
        paths.append((amount, tuple(reversed(chosen))))
        sent += amount
    return paths


def replay_caps(state, target, work, flow_arc_cap, probe_limit=0):
    """Return necessary paid block ranges for a checked disjoint model."""
    source_model = state['model']
    if source_model is None:
        return dict(status='no_structural_model')
    terms = source_model['terms']
    original_sites = set()
    for term in terms:
        sites = set(term.sites)
        if (term.uniform != 1 or term.scoped.denominator != 1 or len(sites) != len(term.sites)
                or original_sites.intersection(sites)):
            raise ValueError('Structural owners must pay disjoint original integer changes')
        original_sites.update(sites)
    originals = [term.original for term in terms]
    budget = target - source_model['residue'] - sum(originals)
    low = [max(0, int(term.scoped) - original) for term, original in zip(terms, originals, strict=True)]
    model = dict(floors=originals, ranks=source_model['ranks'], clauses=source_model['clauses'])
    high = [max(fixed, height) for fixed, height in zip(low, caps(model), strict=True)]
    policy = Search(model, budget, 1, 0)
    work.take(1 + len(terms) + len(model['ranks']) + len(model['clauses']))
    normalized = policy.propagate(low, high)
    if normalized is None:
        return dict(status='excluded_propagation', unshifted_surplus_budget=budget, lower=sum(low))
    low, high = normalized
    edges, heights, _, _ = policy.remaining(low)
    if any(height > limit - fixed for height, fixed, limit in zip(heights, low, high, strict=True)):
        raise ValueError('Threshold network exceeds propagated normalized ranges')
    count = sum(heights)
    estimate = 2 * len(edges) + 4 * count
    if estimate > flow_arc_cap:
        return dict(status='flow_arc_cap', graph_estimate=estimate)
    work.take(estimate)
    meter = Counter()
    try:
        flow_value, _, offsets, _, flow = threshold_relaxation(edges, heights, meter, retain_residual=True)
    except RecursionError:
        return dict(status='flow_depth_cap', graph_estimate=estimate)
    total_twice = 2 * (source_model['residue'] + sum(originals) + sum(low)) + flow_value
    slack = 2 * target - total_twice
    header = dict(unshifted_surplus_budget=budget, doubled_floor=total_twice, doubled_slack=slack,
                  thresholds=count, doubled_flow=flow_value, graph_arcs=meter['flow_arcs'])
    if slack < 0:
        return dict(header, status='excluded_flow')
    strong = [tuple(flow.target[arc] for arc in arcs if flow.capacity[arc] > slack) for arcs in flow.edges]
    tails = [[] for _ in strong]
    for v, row in enumerate(strong):
        work.take(1 + len(row))
        for u in row:
            tails[u].append(v)
    src, sink = 2 * count, 2 * count + 1
    after_source = closure(strong, (src,), work)
    before_sink = closure(tails, (sink,), work)
    if after_source & (1 << sink):
        raise ValueError('Residual max flow has an augmenting path')
    sampled = found = 0
    closed = [None] * len(terms)
    order = range(len(terms))
    if probe_limit:
        order = sorted(order, key=lambda i: (len(terms[i].sites), heights[i], i))
    for i in order:
        term, fixed, height = terms[i], low[i], heights[i]
        minimum = fixed
        maximum = fixed + height
        certificates = []
        for k in range(1, height + 1):
            left = offsets[i] + k - 1
            right = left + count
            for present in (True, False):
                here, other = (left, right) if present else (right, left)
                if after_source & (1 << other):
                    blocked = src, other
                elif before_sink & (1 << here):
                    blocked = here, sink
                elif closure(strong, (here,), work) & (1 << other):
                    blocked = here, other
                elif sampled < probe_limit and slack <= 2:
                    sampled += 1
                    paths = capped_residual_flow(flow, (src, here), {sink, other}, slack, work)
                    if paths is None:
                        continue
                    found += 1
                    blocked = dict(augmentations=paths)
                else:
                    continue
                certificates.append((k, present, blocked))
                if present:
                    maximum = min(maximum, fixed + k - 1)
                else:
                    minimum = max(minimum, fixed + k)
        if minimum > maximum:
            return dict(header, status='excluded_residual_implications',
                        conflicting_block=i, lower=minimum, upper=maximum, certificates=certificates)
        # Any paid changes after its last threshold were omitted by the cut.
        # Each such change consumes two units of the remaining doubled slack.
        restored_cap = maximum + (slack // 2 if maximum == fixed + height else 0)
        if restored_cap > maximum and height and sampled < probe_limit and slack == 2:
            last = offsets[i + 1] - 1
            sampled += 1
            paths = capped_residual_flow(flow, (src, last), {sink, last + count}, 0, work)
            if paths is not None:
                found += 1
                restored_cap = maximum
                certificates.append(('overhang', 1, dict(augmentations=paths)))
        closed[i] = dict(block=i, sites=term.sites, intrinsic=term.original,
                         minimum=term.original + minimum, maximum=term.original + restored_cap,
                         normalized_maximum=term.original + maximum, propagated=fixed,
                         thresholds=height, proofs=certificates)
    return dict(header, status='open', residual_probes=sampled, residual_vetoes=found, blocks=closed)


def recover_cuts(state, ranges, work):
    required, forbidden = set(state['required']), set(state['forbidden'])
    basis = state['columns']
    ref = state['reference_bit']
    named = ref - 1
    singleton = singleton_floors(state, work)
    evidence = []
    for row in ranges:
        sites = row['sites']
        joint_floor = sum(singleton.get(site, 0) for site in sites)
        if joint_floor > row['maximum']:
            return None, None, [dict(block=row['block'], floor=joint_floor, cap=row['maximum'])]
        for site in sites:
            column = basis.get(site, ())
            if len(column) != 2:
                continue
            cut, = (piece for piece in column if not piece & ref)
            if cut.bit_count() < 2 or cut == named:
                continue
            ceiling = row['maximum'] - (joint_floor - singleton[site])
            if ceiling == 1 and cut not in required:
                required.add(cut)
                evidence.append(dict(block=row['block'], site=site, cut=hex(cut), required=True, cap=ceiling))
            elif ((len(sites) == 1 and row['minimum'] >= 2) or singleton[site] >= 2) and cut not in forbidden:
                forbidden.add(cut)
                evidence.append(dict(block=row['block'], site=site, cut=hex(cut), required=False, cap=ceiling))
    return frozenset(required), frozenset(forbidden), evidence


def scope_conflict(required, forbidden, work):
    shared = required & forbidden
    if shared:
        return [hex(min(shared))]
    for left, right in combinations(sorted(required), 2):
        work.take()
        if conflict(left, right):
            return [hex(left), hex(right)]
    return None


def cut_scope(required, forbidden):
    return dict(required=sorted(map(hex, required)), forbidden=sorted(map(hex, forbidden)))


def rounds(state, target, work, flow_arc_cap, maximum, probe_limit=0):
    """Derive scope facts and reprice their covered owners at this cutoff."""
    result = []
    for ordinal in range(maximum):
        incoming = cut_scope(state['required'], state['forbidden'])
        try:
            proof = replay_caps(state, target, work, flow_arc_cap, probe_limit)
        except ReplayLimit:
            result.append(dict(status='work_cap', scope=incoming))
            break
        proof['scope'] = incoming
        result.append(proof)
        if proof['status'] != 'open':
            break
        try:
            new, banned, facts = recover_cuts(state, proof['blocks'], work)
            contradiction = None if new is None else scope_conflict(new, banned, work)
        except ReplayLimit:
            proof['status'] = 'work_cap'
            break
        proof['forced'] = facts
        if new is not None:
            proof.update(cut_scope(new, banned))
        if new is None or contradiction:
            proof['status'] = 'excluded_required_cuts'
            if contradiction:
                proof['contradiction'] = contradiction
            break
        if (new, banned) == (state['required'], state['forbidden']) or ordinal + 1 == maximum:
            break
        state = dict(state, required=new, forbidden=banned)
        ledgers, spent = state['reprice'](new, banned)
        proof['repricing_work'] = spent
        if not ledgers:
            proof['status'] = 'reprice_cap'
            break
        disjoint, = (row for row in ledgers if row.name == 'disjoint')
        state['model'] = dict(state['model'], terms=disjoint.terms, residue=int(disjoint.residue))
        state['ledgers'] = ledgers
    return state, result


def main():
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument('receipt', type=Path, help='independently replayable native Source receipt')
    cli.add_argument('source', type=Path, help='the Source protobuf pinned in the receipt')
    cli.add_argument('cutoff', type=int, help='inclusive score threshold')
    cli.add_argument('output', type=Path)
    cli.add_argument('--work', type=int, default=20_000_000, help='work allowance for residual bounds')
    cli.add_argument('--replay-work', type=int, default=LIMITS['replay_work'],
                     help='independent proof replay and scoped repricing allowance')
    cli.add_argument('--flow-arcs', type=int, default=80_000, help='maximum estimated doubled-flow graph size')
    cli.add_argument('--rounds', type=int, default=3)
    cli.add_argument('--residual-probes', type=int, default=0,
                     help='additional bounded residual augmentations to probe per round')
    cli.add_argument('--verify', type=Path, help='compare with a previous proof, ignoring process RSS')
    args = cli.parse_args()
    allowances = dict(work=args.work, replay_work=args.replay_work, flow_arcs=args.flow_arcs,
                      rounds=args.rounds, residual_probes=args.residual_probes)
    if args.cutoff < 0 or min(allowances.values()) < 0:
        cli.error('cutoff and allowances must be nonnegative')

    state = fresh_native(args.receipt, args.source, args.cutoff,
                         dict(LIMITS, replay_work=args.replay_work), keep_pricer=True)
    starting_scope = cut_scope(state['required'], state['forbidden'])
    work = Work(args.work)
    if state['lower'] > args.cutoff:
        result = [dict(status='excluded_native_floor')]
    elif args.rounds == 0:
        result = [dict(status='round_cap')]
    else:
        state, result = rounds(state, args.cutoff, work, args.flow_arcs, args.rounds, args.residual_probes)
    excluded = result[-1]['status'].startswith('excluded')
    lower = max(state['lower'], args.cutoff + 1 if excluded else state['lower'])
    if lower > state['upper']:
        raise ValueError('Residual cutoff proof contradicts the checked upper bound')
    report = dict(kind='cutoff_residual_caps_v1', cutoff=args.cutoff, lower=lower, upper=state['upper'],
                  input=state['evidence'], initial_scope=starting_scope,
                  limits=allowances, charged_work=args.work - work.left,
                  peak_rss_kib=resource.getrusage(resource.RUSAGE_SELF).ru_maxrss,
                  rounds=result, decision='excluded' if excluded else 'open')
    rendered = json.dumps(report, indent=2) + '\n'
    if args.verify:
        expected = json.loads(args.verify.read_bytes())
        actual = json.loads(rendered)
        expected.pop('peak_rss_kib', None)
        actual.pop('peak_rss_kib')
        if actual != expected:
            raise ValueError('Cold residual cutoff proof differs')
    with args.output.open('x') as out:
        out.write(rendered)
    print(report['decision'], report['lower'], report['upper'], report['charged_work'], flush=True)


if __name__ == '__main__':
    main()
