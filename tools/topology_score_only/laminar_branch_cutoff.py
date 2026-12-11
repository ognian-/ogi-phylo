"""Reprice a checked cutoff by branching on one projected score."""

import argparse
from dataclasses import asdict, is_dataclass, replace
from fractions import Fraction
import json
from pathlib import Path

from forced_block_bounds import ReplayLimit, Work
from laminar_cutoff_continue import LIMITS as CONTINUATION, cut_languages, fresh_native, projection
from split_frontier import scope


LIMITS = dict(replay_work=CONTINUATION['replay_work'], model_work=3_000_000, score_cases=8,
              split_work=12_000_000, split_checks=80, split_trials=25_000, split_cases=16,
              catalog_work=3_000_000, graph_work=6_000_000, edge_trials=100_000,
              trees=10_000, placements=12_000, floor_work=3_000_000, floor_groups=3,
              chart_work=4_000_000, chart_productions=18_000, chart_rows=18_000,
              shared_cases=64)
JOINT_LIMITS = dict(joint_work=55_000_000, joint_group_work=15_000_000, joint_groups=15,
                    joint_cases=256, implied_work=12_000_000, symbolic_work=150_000_000,
                    symbolic_factor_rows=80_000, paired_probes=64)


def plain(value):
    """Render proof values without changing rational or integer meaning."""
    if is_dataclass(value):
        return plain(asdict(value))
    if isinstance(value, Fraction):
        return str(value)
    if isinstance(value, dict):
        return {key: plain(item) for key, item in value.items()}
    if isinstance(value, (tuple, list, set, frozenset)):
        return [plain(item) for item in (sorted(value) if isinstance(value, (set, frozenset)) else value)]
    return value


def pivot_term(state, block):
    terms = [term for ledger in state['ledgers'] if ledger.name == 'disjoint' for term in ledger.terms
             if term.label == f'block:{block}']
    if len(terms) != 1 or terms[0].uniform != 1 or not 1 < len(terms[0].sites) <= 32:
        raise ValueError('pivot must be a checked multi-column original block')
    return terms[0]


def prepare_split_rule(old, term, projected, limits):
    from laminar_split_obligations import mine_split_obligation, replay_split_obligation

    work = Work(limits['split_work'])
    mined = mine_split_obligation(projected, term.sites, old['universe'], term.original,
                                  old['required'], old['forbidden'], work,
                                  trial_limit=limits['split_trials'], check_limit=limits['split_checks'])
    replayed = None
    checked = None
    if mined['obligation'] is not None:
        replay_work = Work(limits['split_work'])
        result = replay_split_obligation(projected, term.sites, old['universe'], term.original,
                                         mined['obligation'], replay_work, trial_limit=limits['split_trials'])
        checked = result.get('checked') if result['status'] == 'verified' else None
        replayed = dict(status=result['status'], work=limits['split_work'] - replay_work.left)
    return checked, dict(mine=plain(mined), replay=replayed, work=limits['split_work'] - work.left)


def prepare_catalogue(state, term, projected, maximum, limits, literal):
    from laminar_near_floor import iter_connector_realizations

    work = Work(limits['catalog_work'])
    cases = {} if maximum < term.original else {case.score: case for case in iter_connector_realizations(
        projected, len(term.sites), state['universe'], term.original, maximum, work, expand_placements=False,
        minimum_score=not literal, normalize_floor=True)}
    report = [dict(score=case.score, complete=case.complete, status=case.reason,
                   numerical_families=len(case.families), work=case.work) for case in cases.values()]
    return cases, dict(scores=report, work=limits['catalog_work'] - work.left, literal=literal)


def graph_check(catalogue, required, forbidden, limits):
    from laminar_connector_feasibility import connector_feasibility

    work = Work(limits['graph_work'])
    result = connector_feasibility(catalogue, required, forbidden, work, trial_limit=limits['edge_trials'],
                                   tree_limit=limits['trees'], placement_limit=limits['placements'])
    return result.excluded and result.complete, dict(status=result.status, complete=result.complete,
        necessary_survivors=result.necessary_survivors, reason=result.reason, metrics=plain(result.metrics),
        work=limits['graph_work'] - work.left)


def floor_grammars(state, budgets, pivot_sites, limits):
    from laminar_full_chart import union_language

    work = Work(limits['floor_work'])
    selected = sorted((row for row in budgets if row.sites != pivot_sites and len(row.sites) > 1 and
                       row.lower == row.intrinsic == row.maximum), key=lambda row: (len(row.sites), row.sites))
    rows = []
    grammars = []
    connector_limits = dict(CONTINUATION, edge_trials=limits['edge_trials'], port_trees=limits['trees'])
    named = state['reference_bit'] - 1
    for budget in selected[:limits['floor_groups']]:
        if not work.left:
            break
        try:
            lower, complete, _, result = cut_languages(state, budget, connector_limits, work)
        except ReplayLimit:
            rows.append(dict(sites=budget.sites, status='work_cap'))
            break
        rows.append(dict(sites=budget.sites, lower=lower, case=result))
        if lower > budget.maximum:
            return True, (), dict(groups=rows, work=limits['floor_work'] - work.left)
        if complete:
            grammars.append(union_language(named, complete))
    return False, tuple(grammars), dict(groups=rows, work=limits['floor_work'] - work.left)


def score_chart(state, target, limits, grammars=(), prepared=None):
    from laminar_full_chart import intersect_language, scaffold_language, score_basis_from_columns, score_full_language

    work = Work(limits['chart_work'])
    named = state['reference_bit'] - 1
    try:
        basis = score_basis_from_columns(state['columns'], state['reference_bit'], work)
        language = prepared
        if language is None:
            scaffold = scaffold_language(named, state['required'], state['forbidden'], work)
            language = intersect_language(named, (*grammars, scaffold)) if grammars else scaffold
    except ReplayLimit:
        return dict(status='work_cap', excluded=False, attained=False, work=limits['chart_work'] - work.left)
    result = score_full_language(basis, language, target, work, production_cap=limits['chart_productions'],
                                 row_cap=limits['chart_rows'], cell_cap=limits['chart_rows'], find_any=True)
    return dict(result, preparation_and_chart_work=limits['chart_work'] - work.left)


def tighten_singletons(state, budgets):
    """A binary column costs one exactly when its state split is present."""
    required, forbidden = set(state['required']), set(state['forbidden'])
    forces = []
    named = state['reference_bit'] - 1
    for budget in budgets:
        if len(budget.sites) != 1:
            continue
        column = state['columns'].get(budget.sites[0], ())
        if len(column) != 2:
            continue
        cut = next(part for part in column if not part & state['reference_bit'])
        if cut.bit_count() < 2 or cut == named:
            continue
        if budget.maximum == 1 and cut not in required:
            required.add(cut)
            forces.append(dict(site=budget.sites[0], cut=hex(cut), required=True))
        elif budget.lower >= 2 and cut not in forbidden:
            forbidden.add(cut)
            forces.append(dict(site=budget.sites[0], cut=hex(cut), required=False))
    return dict(state, required=frozenset(required), forbidden=frozenset(forbidden)), forces


def inconsistent(required, forbidden):
    from split_proof import conflict

    ordered = sorted(required)
    return bool(required & forbidden or any(conflict(a, b) for i, a in enumerate(ordered) for b in ordered[:i]))


def reprice_branch(state, target, equality, budgets, limits):
    from laminar_budget_cases import score_budget

    fresh_ledgers, work = state['reprice'](state['required'], state['forbidden'])
    if not fresh_ledgers:
        return state, budgets, False, dict(status='work_cap', pricing_work=work)
    old_ledgers = {row.name: row for row in state['ledgers']}
    ledgers = []
    for row in fresh_ledgers:
        old = old_ledgers[row.name]
        terms = []
        for a, b in zip(row.terms, old.terms, strict=True):
            if (a.label, a.support, a.factor) != (b.label, b.support, b.factor):
                raise ValueError('reprice changes the original-coordinate owner')
            terms.append(replace(a, scoped=max(a.scoped, b.scoped)))
        ledgers.append(replace(row, residue=max(old.residue, row.residue), terms=tuple(terms)))
    model = state['model']
    if model is not None:
        disjoint, = (row for row in ledgers if row.name == 'disjoint')
        model = dict(model, terms=disjoint.terms, residue=int(disjoint.residue))
    caps = dict(state['caps'])
    for row in budgets:
        caps[row.sites] = min(row.maximum, caps.get(row.sites, target))
    state = dict(state, ledgers=tuple(ledgers), model=model, caps=caps)
    meter = Work(limits['model_work'])
    result = score_budget(state, target, meter, equalities=(equality,))
    return state, (result.budgets or budgets), result.excluded, dict(status=result.reason, totals=result.totals,
        pricing_work=work, model_work=limits['model_work'] - meter.left)


def examine_scope(state, target, score, term, budgets, catalogue, cuts, limits, clause_debit, joint=False):
    required, forbidden = frozenset(cuts['required']), frozenset(cuts['forbidden'])
    report = dict(scope=scope(required, forbidden), clause_active=cuts['active'], excluded=False)
    if inconsistent(required, forbidden):
        return dict(report, status='inconsistent', excluded=True)
    if cuts['active'] and clause_debit and score < clause_debit:
        return dict(report, status='conditional_split_rule', excluded=True)
    state = dict(state, required=required, forbidden=forbidden)
    state, budgets, excluded, pricing = reprice_branch(state, target, (term.sites, score), budgets, limits)
    report['pricing'] = pricing
    if excluded:
        return dict(report, status='repriced_budget_excluded', excluded=True)
    state, forces = tighten_singletons(state, budgets)
    required, forbidden = state['required'], state['forbidden']
    report['forced_singletons'] = forces
    if inconsistent(required, forbidden):
        return dict(report, status='inconsistent', excluded=True)
    if joint:
        from laminar_joint_recipe import joint_scope

        proof = joint_scope(state, target, (term.sites, score), budgets, limits)
        return dict(report, joint=proof, status=proof['status'], excluded=proof['excluded'])
    if score in catalogue:
        excluded, connector = graph_check(catalogue[score], required, forbidden, limits)
        report['connector'] = connector
        if excluded:
            return dict(report, status='projected_score_excluded', excluded=True)
    excluded, grammars, floor_report = floor_grammars(state, budgets, term.sites, limits)
    report['floors'] = floor_report
    if excluded:
        return dict(report, status='pinned_floor_excluded', excluded=True)
    # A complete projected floor cover may be intersected with this scope.
    # An open projected search otherwise supplies no restriction to the chart.
    chart = score_chart(state, target, limits, grammars)
    report['chart'] = chart
    return dict(report, status=chart['status'], excluded=chart['excluded'])


def test_branch(state, target, child, term, catalogue, checked, limits, joint=False):
    from laminar_split_obligations import split_obligation_cases

    equality, = child.equalities
    sites, score = equality
    if sites != term.sites:
        raise ValueError('branch equality differs from the original projection')
    state, forces = tighten_singletons(state, child.budgets)
    report = dict(score=score, budget=plain(child), forced_singletons=forces, contexts=[], coverage_complete=True)
    if child.excluded:
        return dict(report, status='budget_excluded', excluded=True, attained=None)

    root_scope = dict(required=sorted(state['required']), forbidden=sorted(state['forbidden']), active=False)
    if inconsistent(state['required'], state['forbidden']):
        return dict(report, status='inconsistent', excluded=True, attained=None)
    scopes = [root_scope]
    debit = term.original + 1 if checked else None
    if checked:
        meter = Work(limits['split_work'])
        split = split_obligation_cases(checked, state['required'], state['forbidden'], meter,
                                       case_limit=limits['split_cases'], truth_table=True)
        report['obligation_cover'] = plain(split)
        del report['obligation_cover']['cases']
        if split['complete']:
            scopes = split['cases']
        else:
            split = split_obligation_cases(checked, state['required'], state['forbidden'], meter,
                                           case_limit=limits['split_cases'])
            if split['complete']:
                scopes = split['cases']
            report['obligation_cover']['fallback'] = 'first_falsifier' if split['complete'] else 'unsplit'
    traces = [examine_scope(state, target, score, term, child.budgets, catalogue, cuts, limits, debit, joint)
              for cuts in scopes]
    report['contexts'] = traces
    excluded = all(trace['excluded'] for trace in traces)
    values = [chart['score'] for trace in traces if (chart := trace.get('chart')) and chart['attained']]
    return dict(report, status='excluded' if excluded else 'attained' if values else 'open',
                excluded=excluded, attained=min(values) if values else None)


def experiment(state, old, target, block, limits, *, literal=False, skip_shared=False, joint=False):
    from laminar_budget_cases import branch_projection
    from laminar_shared_cover import derive_shared_cover, shared_cover_language

    term = pivot_term(state, block)
    older = pivot_term(old, block)
    if (older.sites, older.original, old['universe']) != (term.sites, term.original, state['universe']):
        raise ValueError('historical cut scope uses a different original projection')
    project_work = Work(limits['catalog_work'])
    projected = projection(state['columns'], term.sites, state['universe'], project_work)
    checked, conditional = prepare_split_rule(old, term, projected, limits)
    print('split rule', conditional['mine']['status'], conditional['replay'], flush=True)
    model = Work(limits['model_work'])
    branch = branch_projection(state, target, term.sites, model, case_limit=limits['score_cases'])
    print('score range', branch.lower, branch.maximum, 'complete', branch.complete, flush=True)
    catalogue, catalogue_receipt = ({}, None) if joint else prepare_catalogue(state, term, projected,
        max((child.equalities[0][1] for child in branch.children if not child.excluded),
            default=term.original - 1), limits, literal)

    results = []
    for child in branch.children:
        result = test_branch(state, target, child, term, catalogue, checked, limits, joint)
        results.append(result)
        print('score', result['score'], result['status'], 'contexts', len(result['contexts']),
              'pinned', sum(row['lower'] == row['maximum'] for row in result['budget']['budgets']), flush=True)

    shared = None
    if not skip_shared:
        cover_work = Work(limits['chart_work'])
        cover = derive_shared_cover(state, target, cover_work, case_cap=limits['shared_cases'])
        shared = dict(cover=plain(cover))
        if cover['complete'] and cover['cases']:
            try:
                grammar = shared_cover_language(state, cover, cover_work)
            except ReplayLimit:
                shared['status'] = 'preparation_cap'
            else:
                shared['chart'] = score_chart(state, target, limits, prepared=grammar)
        shared['work'] = limits['chart_work'] - cover_work.left

    exhausted = branch.complete and (branch.parent.excluded or all(result['excluded'] for result in results))
    if shared and ((shared['cover']['complete'] and shared['cover']['excluded']) or
                   shared.get('chart', {}).get('excluded')):
        exhausted = True
    attained = [result['attained'] for result in results if result['attained'] is not None]
    if shared and shared.get('chart', {}).get('attained'):
        attained.append(shared['chart']['score'])
    lower = max(state['lower'], target + 1 if exhausted else state['lower'])
    upper = min([state['upper'], *attained])
    if lower > upper:
        raise ValueError('cutoff exclusion contradicts original-column attainment')
    return dict(kind='budget_split_connector_proof_v1', target=target, lower=lower, upper=upper,
                decision='excluded' if exhausted else 'attained' if attained else 'open',
                evidence=state['evidence'], previous_evidence=old['evidence'],
                parent_scope=scope(state['required'], state['forbidden']),
                pivot=dict(index=block, sites=term.sites, intrinsic=term.original),
                conditional=conditional, catalogue=catalogue_receipt,
                budget=dict(lower=branch.lower, maximum=branch.maximum, complete=branch.complete,
                            parent=plain(branch.parent), probes=branch.probes, work=limits['model_work'] - model.left),
                results=results, shared=shared, limits=limits)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('receipt', type=Path, help='independently replayable native receipt')
    parser.add_argument('source', type=Path)
    parser.add_argument('target', type=int)
    parser.add_argument('output', type=Path)
    parser.add_argument('--block', type=int, required=True, help='original disjoint block to branch on')
    parser.add_argument('--prior-cutoff', type=int, required=True, help='earlier scope for mining cut premises')
    parser.add_argument('--skip-shared-cover', action='store_true')
    mode = parser.add_mutually_exclusive_group()
    mode.add_argument('--literal-catalog', action='store_true')
    mode.add_argument('--joint-cover', action='store_true',
                      help='use complete arrangement covers and symbolic projected connector checks')
    parser.add_argument('--verify', type=Path)
    for name, value in (LIMITS | JOINT_LIMITS).items():
        parser.add_argument('--' + name.replace('_', '-'), type=int, default=value)
    args = parser.parse_args()
    enabled = LIMITS | JOINT_LIMITS if args.joint_cover else LIMITS
    limits = {name: getattr(args, name) for name in enabled}
    if not 0 <= args.prior_cutoff < args.target or min(limits.values()) < 0:
        parser.error('expected a prior cutoff below the target and nonnegative limits')
    state = dict(fresh_native(args.receipt, args.source, args.target, limits, keep_pricer=True),
                 proof_target=args.target)
    old = dict(fresh_native(args.receipt, args.source, args.prior_cutoff, limits), proof_target=args.prior_cutoff)
    proof = experiment(state, old, args.target, args.block, limits,
                       literal=args.literal_catalog, skip_shared=args.skip_shared_cover, joint=args.joint_cover)
    rendered = json.dumps(plain(proof), indent=2) + '\n'
    if args.verify and rendered != args.verify.read_text():
        raise ValueError('cold score-branch and connector proof differs')
    with args.output.open('x') as out:
        out.write(rendered)
    print(proof['decision'], proof['lower'], proof['upper'], flush=True)


if __name__ == '__main__':
    main()
