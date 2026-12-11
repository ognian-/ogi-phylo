"""Cold-replay a native cutoff and propagate priced binary split implications."""

import argparse
from collections import Counter
from dataclasses import replace
from itertools import combinations
import json
from pathlib import Path

from forced_block_bounds import Work
from laminar_budget_cases import score_budget
from laminar_cutoff_continue import LIMITS, fresh_native
from refinement_chart import hierarchy
from split_frontier import scope
from split_proof import conflict


def scoped_price(state, target, work, *, equalities=()):
    """Reprice a checked descendant scope and retain inherited paid floors.

    The native pricer owns its replay meter. `work` bounds the subsequent
    score budget. A refused price or score check leaves the arm open.
    """
    if state['proof_target'] != target:
        raise ValueError('scope price uses a different cutoff')
    required, forbidden = state['required'], state['forbidden']
    if required & forbidden or any(conflict(a, b) for a, b in combinations(required, 2)):
        return state, None, dict(status='inconsistent', excluded=True, pricing_work=0, model_work=0)
    fresh, pricing_work = state['reprice'](required, forbidden)
    if not fresh:
        return state, None, dict(status='pricing_work_cap', excluded=False,
                                 pricing_work=pricing_work, model_work=0)

    inherited = {ledger.name: ledger for ledger in state['ledgers']}
    if set(inherited) != {ledger.name for ledger in fresh} or len(fresh) != len(inherited):
        raise ValueError('scope pricing changes the checked ledgers')
    ledgers, debits = [], {}
    for row in fresh:
        old = inherited[row.name]
        terms = []
        for current, previous in zip(row.terms, old.terms, strict=True):
            if ((current.label, current.support, current.factor, current.intrinsic) !=
                    (previous.label, previous.support, previous.factor, previous.intrinsic)):
                raise ValueError('scope pricing changes an original-coordinate owner')
            terms.append(replace(current, scoped=max(current.scoped, previous.scoped)))
        residue = max(row.residue, old.residue)
        ledgers.append(replace(row, residue=residue, terms=tuple(terms)))
        debits[row.name] = str(residue - old.residue + sum(
            current.scoped - previous.scoped for current, previous in zip(terms, old.terms, strict=True)))

    model = state['model']
    if model is not None:
        disjoint, = (row for row in ledgers if row.name == 'disjoint')
        if disjoint.residue.denominator != 1:
            raise ValueError('disjoint score budget has a fractional residual')
        model = dict(model, terms=disjoint.terms, residue=int(disjoint.residue))
    priced = dict(state, ledgers=tuple(ledgers), model=model)
    budget = score_budget(priced, target, work, equalities=equalities)
    return priced, budget, dict(status=budget.reason, excluded=budget.excluded,
        pricing_work=pricing_work, model_work=budget.work, totals=budget.totals,
        residual=budget.residual, model_status=budget.model['status'],
        model_nodes=budget.model.get('nodes'), debits=debits)


def split_priority(state):
    """Order original binary splits once, using the checked starting scaffold."""
    required, forbidden = state['required'], state['forbidden']
    reference = state['reference_bit']
    named = reference - 1
    counts = Counter(next(group for group in partition if not group & reference)
                     for partition in state['columns'].values() if len(partition) == 2)
    children = hierarchy(required, named)
    arity = max(map(len, children.values()))
    order = []
    for cut, count in counts.items():
        if (not 1 < cut.bit_count() < named.bit_count() or cut in required or cut in forbidden or
                any(conflict(cut, retained) for retained in required)):
            continue
        owner = min((region for region in children if cut & region == cut), key=int.bit_count)
        merged = sum(bool(child & cut) for child in children[owner])
        rest = max((len(row) for region, row in children.items() if region != owner), default=0)
        present_arity = max(rest, len(children[owner]) - merged + 1, merged)
        pressure = sum(amount for pattern, amount in counts.items() if conflict(cut, pattern))
        order.append((present_arity, -count, -pressure, cut))
    return arity, tuple(sorted(order))


def propagate_scope(state, target, *, pairs, pricing_work, model_work, equalities=(), order=None):
    """Return the narrowed scope, its open budget, and a replayable decision.

    Every inference is conditional on the supplied scope and equalities.
    When an explicit order is given, only applicable masks in it are tried.
    """
    if (type(target) is not int or target < 0 or state['proof_target'] != target or
            any(type(n) is not int or n < 0 for n in (pairs, pricing_work, model_work))):
        raise ValueError('invalid cutoff or split propagation allowance')
    initial = scope(state['required'], state['forbidden'])
    baseline = state['lower'], state['upper']
    native = state['evidence']
    initial_arity, choices = split_priority(state)
    equalities = tuple(equalities)
    if order is not None:
        by_cut = {row[-1]: row for row in choices}
        choices = tuple(by_cut[cut] for cut in dict.fromkeys(order) if cut in by_cut)
    queue = [dict(split=hex(cut), arity_with=arity, site_count=-count, conflicts=-pressure)
             for arity, count, pressure, cut in choices]
    records = []
    spent = 0
    budget = None
    closed = baseline[0] > target or state['excluded']
    status = 'prior_exclusion' if closed else 'queue_exhausted'
    initial_budget = None
    if not closed:
        budget = score_budget(state, target, Work(model_work), equalities=equalities)
        initial_budget = dict(status=budget.reason, excluded=budget.excluded, totals=budget.totals,
                              residual=budget.residual, model_status=budget.model['status'], work=budget.work)
        if budget.excluded:
            closed = True
            status = 'budget_excluded'
    for offer, (_, _, _, cut) in zip(queue, choices, strict=True):
        if closed:
            break
        required, forbidden = state['required'], state['forbidden']
        if cut in required or cut in forbidden or any(conflict(cut, retained) for retained in required):
            continue
        if len(records) == pairs:
            status = 'pair_cap'
            break
        if spent >= pricing_work:
            status = 'pricing_work_cap'
            break
        present, present_budget, positive = scoped_price(dict(state, required=required | {cut}),
            target, Work(model_work), equalities=equalities)
        absent, absent_budget, negative = scoped_price(dict(state, forbidden=forbidden | {cut}),
            target, Work(model_work), equalities=equalities)
        spent += positive['pricing_work'] + negative['pricing_work']
        row = dict(offer, scope=scope(required, forbidden), present=positive, absent=negative)
        records.append(row)
        if positive['excluded'] and negative['excluded']:
            closed = True
            status = 'excluded'
            break
        if positive['excluded']:
            state, budget = absent, absent_budget
            row['forced'] = 'forbidden'
        if negative['excluded']:
            state, budget = present, present_budget
            row['forced'] = 'required'
        if any(arm['status'] == 'pricing_work_cap' for arm in (positive, negative)):
            status = 'pricing_work_cap'
            break

    budget_work = 0
    if not closed and budget is None:
        budget = score_budget(state, target, Work(model_work), equalities=equalities)
        budget_work = budget.work
        if budget.excluded:
            closed = True
            status = 'budget_excluded'
    final = scope(state['required'], state['forbidden'])
    final_arity = max(map(len, hierarchy(state['required'], state['reference_bit'] - 1).values()))
    lower = max(baseline[0], target + 1) if closed and not equalities else baseline[0]
    if lower > baseline[1]:
        raise ValueError('split exclusion contradicts the checked Source upper bound')
    report = dict(format=1, target=target, source=native, baseline=list(baseline), lower=lower,
        upper=baseline[1], excluded=closed, status=status, initial=initial, final=final,
        initial_arity=initial_arity, final_arity=final_arity, initial_budget=initial_budget,
        queue=queue, records=records,
        pricing_work=spent, model_work=budget_work + sum(
            row[arm]['model_work'] for row in records for arm in ('present', 'absent')))
    if equalities:
        report['equalities'] = [[list(sites), value] for sites, value in equalities]
    return state, None if closed else budget, report


def propagate(state, target, *, pairs, pricing_work, model_work):
    """Run the default fixed-order split propagation and return its receipt."""
    return propagate_scope(state, target, pairs=pairs, pricing_work=pricing_work, model_work=model_work)[2]


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('receipt', type=Path, help='independently replayable native receipt')
    parser.add_argument('source', type=Path, help='pinned Source protobuf')
    parser.add_argument('target', type=int, help='inclusive TOTAL cutoff')
    parser.add_argument('output', type=Path)
    parser.add_argument('--pairs', type=int, default=80)
    parser.add_argument('--pricing-work', type=int, default=46_000_000,
                        help='start no new pair after this much scoped pricing work')
    parser.add_argument('--model-work', type=int, default=2_000_000, help='score budget work per arm')
    parser.add_argument('--replay-work', type=int, default=LIMITS['replay_work'],
                        help='work per native replay pass, including scoped prices on the continuation pass')
    parser.add_argument('--verify', type=Path, help='regenerate and compare a saved receipt')
    args = parser.parse_args()
    if min(args.target, args.pairs, args.pricing_work, args.model_work, args.replay_work) < 0:
        parser.error('cutoff and work allowances must be nonnegative')
    state = fresh_native(args.receipt, args.source, args.target, dict(LIMITS, replay_work=args.replay_work),
                         keep_pricer=True)
    result = propagate(dict(state, proof_target=args.target), args.target, pairs=args.pairs,
                       pricing_work=args.pricing_work, model_work=args.model_work)
    result['limits'] = dict(pairs=args.pairs, pricing_work=args.pricing_work,
                            model_work=args.model_work, replay_work=args.replay_work)
    if args.verify and result != json.loads(args.verify.read_bytes()):
        raise ValueError('recomputed split propagation differs from the saved receipt')
    with args.output.open('x') as out:
        json.dump(result, out, indent=2)
        out.write('\n')
    print(result['status'], result['lower'], result['upper'], len(result['records']), flush=True)


if __name__ == '__main__':
    main()
