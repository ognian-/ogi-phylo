"""Combine complete arrangement covers with symbolic cutoff exclusions."""

from collections import Counter

from cutoff_split_propagation import propagate_scope
from forced_block_bounds import Work
from laminar_arrangements import arrangement_cover, reprice_arrangements
from laminar_branch_cutoff import reprice_branch
from laminar_implied_cuts import implied_cuts
from laminar_symbolic_connector import symbolic_connector


def binary_order(state):
    named = state['reference_bit'] - 1
    counts = Counter(next(part for part in parts if not part & state['reference_bit'])
                     for parts in state['columns'].values() if len(parts) == 2)
    return sorted((cut for cut in counts if cut.bit_count() >= 2 and cut != named),
                  key=lambda cut: (-counts[cut], cut))


def joint_scope(state, target, equality, budgets, limits):
    state, fresh, paired = propagate_scope(state, target, pairs=limits['paired_probes'],
                                           pricing_work=limits['split_work'], model_work=limits['model_work'],
                                           equalities=(equality,), order=binary_order(state))
    report = dict(paired=paired)
    if paired['excluded']:
        return dict(report, status='paired_split_exclusion', excluded=True)
    if fresh and fresh.budgets:
        budgets = fresh.budgets
    added = implied_cuts(state, budgets, Work(limits['implied_work']))
    report['implied_cuts'] = added
    if added['excluded']:
        return dict(report, status='implied_cut_exclusion', excluded=True)
    if set(added['required']) != state['required'] or set(added['forbidden']) != state['forbidden']:
        state = dict(state, required=frozenset(added['required']), forbidden=frozenset(added['forbidden']))
        state, budgets, excluded, price = reprice_branch(state, target, equality, budgets, limits)
        report['implied_price'] = price
        if excluded:
            return dict(report, status='implied_price_exclusion', excluded=True)
    sites, _ = equality
    pivot, = (row for row in budgets if row.sites == sites)
    settings = dict(groups=limits['joint_groups'], group_work=limits['joint_group_work'],
                    case_cap=limits['joint_cases'], pricing_cases=limits['joint_cases'],
                    model_work=limits['model_work'])
    stages = Work(limits['joint_work'])
    cover = arrangement_cover(state, budgets, stages, limits=settings)
    report['arrangements'] = cover
    priced = reprice_arrangements(state, target, budgets, cover, stages, equalities=(equality,), limits=settings)
    report['arrangement_prices'] = priced
    if priced['excluded']:
        status = cover['status'] if cover['excluded'] else 'arrangement_price_exclusion'
        return dict(report, status=status, excluded=True)
    scopes = None
    if cover['complete'] and cover['cases']:
        by_index = {row['ordinal']: row for row in priced['cases']}
        scopes = []
        for index, row in enumerate(cover['cases']):
            checked = by_index.get(index)
            if checked and checked['excluded']:
                continue
            current = checked.get('final', row) if checked else row
            scopes.append((index, current['required'], current['forbidden']))
    symbol = symbolic_connector(state, pivot, Work(limits['symbolic_work']), scopes=scopes,
                                limits=dict(factor_rows=limits['symbolic_factor_rows']))
    report['symbolic'] = symbol
    return dict(report, status=symbol['status'], excluded=symbol['excluded'])
