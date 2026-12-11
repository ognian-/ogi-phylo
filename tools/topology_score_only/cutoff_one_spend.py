#!/usr/bin/env python3
"""Prove a cutoff with one spare original-column change and bridge exclusions."""

import argparse
from collections import Counter
from dataclasses import dataclass
import json
from pathlib import Path
import time

from block_surplus import bridge_signature
from forced_block_bounds import ReplayLimit, Work
from connector_signatures import floor_networks
from laminar_branch_cutoff import inconsistent, reprice_branch, tighten_singletons
from laminar_budget_cases import score_budget, singleton_floors
from laminar_cutoff_continue import fresh_native, projection
from laminar_near_floor import _family
from signature_case_proof import Network
from split_frontier import scope
from split_proof import conflict


@dataclass(frozen=True)
class Owner:
    label: str
    sites: tuple[int, ...]
    lower: int
    intrinsic: int
    maximum: int | None = None


def unit_owners(state, work):
    ledgers = [row for row in state['ledgers'] if row.name == 'weighted']
    if len(ledgers) != 1:
        return ()
    ledger, = ledgers
    rows = []
    covered = set()
    for term in ledger.terms:
        sites = term.sites
        if (term.uniform != 1 or not sites or len(sites) != len(set(sites)) or covered.intersection(sites) or
                not set(sites) <= state['columns'].keys()):
            return ()
        work.take(len(sites))
        covered.update(sites)
        floor = term.scoped_charge({})
        if floor.denominator != 1:
            return ()
        rows.append(Owner(term.label, sites, int(floor), term.original))
    pointwise = singleton_floors(state, work)
    uncovered = sorted(set(pointwise) - covered)
    if sum(pointwise[site] for site in uncovered) != ledger.residue:
        return ()
    for site in uncovered:
        column = state['columns'][site]
        intrinsic = len(column) - 1
        # A constant internal state equal to a most frequent observation.
        maximum = state['universe'].bit_count() - max(group.bit_count() for group in column)
        rows.append(Owner(f'residual:{site}', (site,), pointwise[site], intrinsic, maximum))
    return tuple(rows)


def refine(state, target, equality, limits):
    """Use only score intervals and binary site implications at this cutoff."""
    result = score_budget(state, target, Work(limits['model_work']), equalities=(equality,))
    events = [dict(status=result.reason, totals=result.totals, model_work=result.work)]
    budgets = result.budgets
    if result.excluded or result.reason == 'work_cap':
        return state, result.excluded, events
    for _ in range(limits['scope_rounds']):
        state, forced = tighten_singletons(state, budgets)
        if not forced:
            break
        if inconsistent(state['required'], state['forbidden']):
            events.append(dict(status='inconsistent', forced=forced))
            return state, True, events
        state, budgets, excluded, row = reprice_branch(state, target, equality, budgets, limits)
        events.append(dict(row, forced=forced))
        if excluded or row['status'] == 'work_cap':
            return state, excluded, events
    return state, False, events


def prove_locks(state, target, requested, limits):
    baseline = score_budget(state, target, Work(limits['model_work']))
    intervals = {row.sites: row for row in baseline.budgets}
    locks, checks = {}, []
    for sites in requested:
        interval = intervals.get(sites)
        row = dict(sites=sites, status='not_one_extra_change', excluded=False)
        if interval and interval.lower + 1 == interval.maximum:
            equality = sites, interval.maximum
            child, excluded, events = refine(state, target, equality, limits)
            row.update(status=events[-1]['status'], excluded=excluded, tested=interval.maximum,
                       scope=scope(child['required'], child['forbidden']), events=events)
            if excluded:
                locks[sites] = interval.lower
        checks.append(row)
    return locks, checks


def payer_cases(state, target, owners, limits):
    for owner in owners:
        score = owner.lower + 1
        record = dict(label=owner.label, sites=owner.sites, floor=owner.lower, score=score)
        if owner.maximum is not None and owner.maximum < score:
            yield dict(record, status='constant_interior_cap', excluded=True), None
            continue
        if state['caps'].get(owner.sites, target) < score:
            yield dict(record, status='checked_score_cap', excluded=True), None
            continue
        caps = {row.sites: min(row.lower + int(row == owner), state['caps'].get(row.sites, target))
                for row in owners}
        branch = dict(state, caps=state['caps'] | caps)
        child, excluded, events = refine(branch, target, (owner.sites, score), limits)
        record.update(status=events[-1]['status'], excluded=excluded, events=events,
                      scope=scope(child['required'], child['forbidden']))
        yield record, (None if excluded else child)


def forced_repeat(projected, required, work):
    """Two straddling observed states force one zero junction and one repeat."""
    pair = None, ()
    for cut in sorted(required):
        work.take(len(projected))
        crossing = [g for g, tips in projected.items() if tips & cut and tips & ~cut]
        if len(crossing) > 2:
            return cut, ()
        if len(crossing) == 2 and pair[0] is None:
            pair = cut, tuple(sorted(crossing))
    return pair


def fixed_repeat(graph, repeated, cut, score, work):
    family = _family(graph, (graph.index[repeated],), graph.universe, score, work)
    placements = [0] * len(family.genomes)
    for names, ids in family.attachments:
        work.take(len(ids))
        if len(ids) == 1:
            placements[ids[0]] = names
        else:
            inside, outside = ids
            placements[inside] = names & cut
            placements[outside] = names & ~cut
    return bridge_signature(family.edges, placements, graph.reference_bit, work)


def bridge_reject(forced, required, forbidden, work):
    work.take(1 + len(forced) * (1 + len(required)))
    return bool(forced & forbidden or any(conflict(a, b) for a in forced for b in required))


def connector_cases(state, owner, cases, limits):
    """Reuse a complete intrinsic-floor catalogue in exact and one-repeat cases."""
    geometry = Work(limits['graph_work'])
    try:
        projected = projection(state['columns'], owner.sites, state['universe'], geometry)
        if len(projected) > limits['observed_cap'] or owner.intrinsic < len(projected) - 1:
            return dict(owner=owner.label, status='outside_catalogue_range', cases={})
        meter = Work(limits['catalogue_work'])
        catalogue = floor_networks(projected, len(owner.sites), owner.intrinsic, meter,
                                   vertex_limit=limits['vertices'], network_limit=limits['support_cap'],
                                   prefix_limit=limits['prefix_cap'])
    except ReplayLimit:
        return dict(owner=owner.label, status='work_cap', cases={})
    result = dict(owner=owner.label, sites=owner.sites, floor=owner.intrinsic,
                  status=catalogue.reason, catalogue_work=catalogue.work, supports=len(catalogue.configurations),
                  vertices=catalogue.catalog, prefixes=catalogue.prefixes, observed=catalogue.distinct,
                  components=catalogue.components, cases={})
    if not catalogue.complete:
        return result

    for record, branch in cases:
        label = record['label']
        required, forbidden = branch['required'], branch['forbidden']
        score = owner.lower + int(label == owner.label)
        before = geometry.left
        count = 0
        closed = True
        status = 'excluded'
        cut, repeated = None, ()
        try:
            if score == owner.intrinsic + 1:
                cut, repeated = forced_repeat(projected, required, geometry)
            if score != owner.intrinsic and cut is None:
                result['cases'][label] = dict(status='outside_repeat_scope', excluded=False)
                continue
            # At the checked floor all projected genotypes are distinct.
            # At floor + 1, two straddlers need one duplicate and a zero
            # junction. The duplicate's names must be on the indicated sides.
            variants = (None,) if cut is None else repeated
            for support in catalogue.configurations:
                if not variants:
                    break
                geometry.take(3 * len(owner.sites) * (len(projected) + len(support)))
                graph = Network(projected, support, len(owner.sites), state['universe'])
                for repeat in variants:
                    signature = graph.bridges(geometry) if repeat is None else fixed_repeat(
                        graph, repeat, cut, score, geometry)
                    count += 1
                    if signature is not None and not bridge_reject(signature, required, forbidden, geometry):
                        closed, status = False, 'bridge_survivor'
                        break
                if not closed:
                    break
        except ReplayLimit:
            closed, status = False, 'work_cap'
        result['cases'][label] = dict(status=status, excluded=closed, score=score, checked_graphs=count,
                                      cut=hex(cut) if cut is not None else None, repeat_identities=repeated,
                                      graph_work=before-geometry.left)
    return result


def certify(state, target, locks, preferred, limits):
    result = dict(cutoff=target, input=state['evidence'], lower=state['lower'], upper=state['upper'],
                  excluded=state['lower'] > target, status='native_bound', limits=limits)
    if result['excluded']:
        return result
    if target >= state['upper']:
        return dict(result, status='cutoff_at_or_above_witness')
    try:
        owners = unit_owners(state, Work(limits['model_work']))
    except ReplayLimit:
        return dict(result, status='work_cap')
    base = sum(owner.lower for owner in owners)
    if not owners or base != target - 1 or state['lower'] <= base:
        return dict(result, status='no_checked_one_spend_partition', ledger_floor=base)
    lock_caps, checks = prove_locks(state, target, locks, limits)
    checked = dict(state, caps=state['caps'] | lock_caps)
    outcomes = tuple(payer_cases(checked, target, owners, limits))
    remaining = [(row, branch) for row, branch in outcomes if branch is not None]
    order = list(preferred) if preferred else [row['label'] for row, _ in remaining]
    by_label = {owner.label: owner for owner in owners}
    if any(label not in by_label for label in order) or len(order) != len(set(order)):
        raise ValueError('connector owners must be unique labels in the checked unit ledger')
    geometric = []
    for label in order:
        owner = by_label[label]
        if not remaining or len(geometric) == limits['connector_groups']:
            break
        if not 1 < len(owner.sites) <= 64 or owner.lower != owner.intrinsic:
            continue
        proof = connector_cases(state, owner, remaining, limits)
        geometric.append(proof)
        remaining = [(row, branch) for row, branch in remaining
                     if not proof['cases'].get(row['label'], {}).get('excluded', False)]
    closed = not remaining
    return dict(result, status='excluded' if closed else 'open', excluded=closed,
                lower=target+1 if closed else state['lower'], ledger_floor=base,
                no_spend='native_lower_excludes', locks=checks,
                payers=[row for row, _ in outcomes], scalar_status=dict(Counter(row['status'] for row, _ in outcomes)),
                connector_groups=geometric, remaining=[row['label'] for row, _ in remaining])


def coordinate_arg(value):
    try:
        sites = tuple(sorted(int(site) for site in value.split(',')))
    except ValueError as exc:
        raise argparse.ArgumentTypeError('lock coordinates must be comma-separated positive integers') from exc
    if not sites or sites[0] <= 0 or len(sites) != len(set(sites)):
        raise argparse.ArgumentTypeError('lock coordinates must be positive and unique')
    return sites


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('receipt', type=Path, help='independently replayable native Source receipt')
    parser.add_argument('source', type=Path, help='original Source protobuf pinned by that receipt')
    parser.add_argument('output', type=Path, help='new JSON proof record')
    parser.add_argument('--cutoff', required=True, type=int)
    parser.add_argument('--lock', action='append', type=coordinate_arg, default=[], help='try a one-extra-score lock')
    parser.add_argument('--connector-owner', action='append', default=[], help='choose and order checked ledger owners')
    defaults = dict(replay_work=100_000_000, model_work=5_000_000, scope_rounds=3, graph_work=8_000_000,
                    catalogue_work=30_000_000, vertices=210_000, prefix_cap=800_000, support_cap=25_000,
                    observed_cap=192, connector_groups=3)
    for field, value in defaults.items():
        parser.add_argument('--' + field.replace('_', '-'), type=int, default=value)
    args = parser.parse_args()
    limits = {field: getattr(args, field) for field in defaults}
    if args.cutoff < 0 or min(limits.values()) < 0 or len(args.lock) != len(set(args.lock)):
        parser.error('cutoff and limits must be nonnegative and score locks must be unique')
    started = time.monotonic()
    state = fresh_native(args.receipt, args.source, args.cutoff, limits, keep_pricer=True)
    if any(site not in state['columns'] for sites in args.lock for site in sites):
        parser.error('score locks must use active original columns')
    report = certify(dict(state, proof_target=args.cutoff), args.cutoff, args.lock, args.connector_owner, limits)
    report.update(kind='topology_cutoff_one_spend_v1', seconds=time.monotonic()-started)
    with args.output.open('x') as out:
        out.write(json.dumps(report, indent=2) + '\n')
    print(f"cutoff {args.cutoff} {report['status']} {report['lower']}..{report['upper']}", flush=True)


if __name__ == '__main__':
    main()
