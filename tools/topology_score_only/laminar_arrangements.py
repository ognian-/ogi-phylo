"""Checked connector arrangement covers and exact prices at one cutoff.

All numerical inputs come from an independently checked scope at one TOTAL
cutoff. Incomplete projected languages may propose work, never narrow the
cover. A covering scaffold records necessary cuts of a whole arrangement.
One surviving scaffold stays open even when its scalar score allocation
fits the budget.
"""

from dataclasses import asdict

from forced_block_bounds import ReplayLimit, Work
from laminar_branch_cutoff import LIMITS as BRANCH, inconsistent, plain, reprice_branch, tighten_singletons
from laminar_budget_cases import score_budget
from laminar_cutoff_continue import LIMITS as CONNECTOR, cut_languages
from split_proof import bits, conflict


DEFAULTS = dict(groups=12, group_work=3_000_000, case_cap=256, pricing_cases=256,
                model_work=300_000, pricing_rounds=2, geometry=True)
PORT_LIMITS = dict(CONNECTOR, edge_trials=300_000, port_trees=30_000, port_states=70_000,
                   placements=50_000, attachment_representatives=0)


class _CorrelatedChoice(Exception):
    pass


class _ArrangementLimit(Exception):
    pass


def _fixed_scope(grammar, root, named, forbidden, work):
    """Read the fixed clades of one spanning tree's zero-port refinement."""
    found = set()
    stack = [root]
    while stack:
        state = stack.pop()
        node = grammar._nodes[state]
        if node.alternatives:
            raise _CorrelatedChoice
        work.take(1 + node.subset.bit_count())
        if node.cover.bit_count() > 1 and node.cover != named:
            found.add(node.cover)
        if node.junction < 0:
            continue
        junction = grammar._junctions[node.junction]
        for ban in junction.forbidden:
            work.take(1 + ban.bit_count())
            if ban & node.subset == ban:
                clade = sum(grammar.cover(junction.atoms[index]) for index in bits(ban))
                if clade not in forbidden:
                    raise ValueError('local zero ban differs from global scope')
        stack.extend(junction.atoms[index] for index in bits(node.subset))
    return frozenset(found)


def _arrangements(languages, named, forbidden, work):
    scopes = {}
    for grammar in languages:
        if not (grammar.complete and grammar.exact and grammar.root is not None
                and grammar.cover(grammar.root) == named):
            raise ValueError('an arrangement requires a complete named language')
        root = grammar._nodes[grammar.root]
        for state in root.alternatives or (grammar.root,):
            scopes[_fixed_scope(grammar, state, named, forbidden, work)] = None
    return tuple(scopes)


def _join_scopes(groups, named, required, forbidden, work, case_cap):
    cases, stages = [required], []
    rows = [(index, _arrangements(group, named, forbidden, work)) for index, group in enumerate(groups)]
    for index, menu in sorted(rows, key=lambda row: (len(row[1]), row[0])):
        joined, crossed = [], 0
        for before in cases:
            for added in menu:
                only_old = before - added
                only_new = added - before
                work.take(1 + len(only_old) * len(only_new))
                if any(conflict(a, b) for a in only_old for b in only_new):
                    crossed += 1
                    continue
                candidate = before | added
                work.take(1 + len(joined))
                if any(kept <= candidate for kept in joined):
                    continue
                joined = [kept for kept in joined if not candidate < kept]
                if len(joined) == case_cap:
                    raise _ArrangementLimit
                joined.append(candidate)
        cases = joined
        stages.append(dict(group=index, options=len(menu), remaining=len(cases), crossings=crossed))
        if not cases:
            break
    return cases, stages


def _settings(limits):
    settings = DEFAULTS | (limits or {})
    for name in DEFAULTS:
        if name != 'geometry' and (type(settings[name]) is not int or settings[name] < 0):
            raise ValueError(f'invalid arrangement allowance {name}')
    if type(settings['geometry']) is not bool:
        raise ValueError('geometry must be a Boolean')
    return settings


def _case(required, forbidden):
    return dict(required=sorted(required), forbidden=sorted(forbidden))


def arrangement_cover(state, budgets, work, *, limits=None, priority=()):
    """Build a bounded union of necessary named scopes for complete languages.

    `priority` identifies explicitly checked projection budgets to try first,
    including exact near-floor equalities. Other selected groups must have
    their score pinned at the original intrinsic floor. Missing any complete
    group only widens the checked cover, and is recorded separately.
    """
    settings = _settings(limits)
    named = state['reference_bit'] - 1
    required, forbidden = frozenset(state['required']), frozenset(state['forbidden'])
    priority = {tuple(sorted(sites)): index for index, sites in enumerate(priority)}
    candidates = [b for b in budgets if 1 < len(b.sites) <= 32 and
                  (b.sites in priority or b.lower == b.intrinsic == b.maximum)]
    candidates.sort(key=lambda b: (priority.get(b.sites, len(priority)), len(b.sites), b.sites))
    attempts = candidates[:settings['groups']]
    group_limits = PORT_LIMITS | settings.get('connector', {})
    completed, preparation, stages = [], [], []
    start = work.left

    def outcome(status, *, complete, excluded=False, cases=()):
        return dict(status=status, tried=bool(preparation), complete=complete, excluded=excluded,
                    candidate_groups=len(candidates), offered_groups=len(attempts), complete_groups=len(completed),
                    all_offers_complete=len(attempts) == len(preparation) == len(completed),
                    preparation=preparation, stages=stages, cases=list(cases), work=start - work.left,
                    source=state.get('evidence'), kernel='spanning_arrangement_scopes_v1')

    if inconsistent(required, forbidden):
        return outcome('inconsistent_scope', complete=True, excluded=True)
    for budget in attempts:
        if not work.left:
            break
        cap = min(settings['group_work'], work.left)
        local = Work(cap)
        try:
            lower, complete, _, proof = cut_languages(state, budget, group_limits, local)
        except ReplayLimit:
            lower, complete, proof = budget.lower, None, dict(status='work_cap')
        used = cap - local.left
        work.take(used)
        row = dict(budget=asdict(budget), lower=lower, case=proof, work=used,
                   complete=complete is not None, admitted=False)
        preparation.append(row)
        if lower > budget.maximum:
            return outcome('projection_excluded', complete=True, excluded=True)
        if complete:
            row['admitted'] = True
            completed.append(complete)

    if not completed:
        return outcome('no_complete_group' if preparation else 'untried', complete=True,
                       cases=(_case(required, forbidden),))
    try:
        scopes, stages = _join_scopes(completed, named, required, forbidden, work, settings['case_cap'])
    except ReplayLimit:
        return outcome('work_cap', complete=False)
    except _ArrangementLimit:
        return outcome('normalization_case_cap', complete=False)
    except _CorrelatedChoice:
        # Keep the original cover when an internal choice needs correlated
        # language handling beyond the fixed-arrangement extraction.
        return outcome('unsupported_correlated_choice', complete=True, cases=(_case(required, forbidden),))
    if not scopes:
        return outcome('empty_arrangement_join', complete=True, excluded=True)
    if any(not required <= cuts or inconsistent(cuts, forbidden) for cuts in scopes):
        raise ValueError('arrangement kernel left its checked named scope')
    ordered = sorted(scopes, key=lambda cuts: tuple(sorted(cuts)))
    return outcome('covered', complete=True, cases=(_case(cuts, forbidden) for cuts in ordered))


def reprice_arrangements(state, target, budgets, cover, work, *, equalities=(), limits=None):
    """Apply checked ledgers to every compatible arrangement scope.

    The native observation pricer owns a separate replay meter already set
    by the caller. Report that geometry work independently of the model
    and join work on `work`. A refusal in either meter keeps the case open.
    """
    settings = _settings(limits)
    if state.get('proof_target', target) != target:
        raise ValueError('arrangement prices belong to a different TOTAL cutoff')
    state = dict(state, proof_target=target, required=frozenset(state['required']),
                 forbidden=frozenset(state['forbidden']))
    equalities = tuple((tuple(sorted(sites)), score) for sites, score in equalities)
    budgets = tuple(budgets)
    anchor = equalities[0] if equalities else next(((b.sites, b.lower) for b in budgets
                                                    if b.lower == b.maximum), None)
    start = work.left
    traces = []
    geometry_work = 0

    def result(status, *, complete, excluded=False):
        checked = sum(row['status'] != 'untried' for row in traces)
        return dict(status=status, tried=bool(checked), complete=complete, excluded=excluded,
                    checked=checked, total=len(cover['cases']), work=start-work.left, geometry_work=geometry_work,
                    equalities=equalities, cases=traces)

    if cover['excluded']:
        if not cover['complete']:
            raise ValueError('an incomplete arrangement cover cannot exclude its scope')
        return result(cover['status'], complete=True, excluded=True)
    if not cover['complete']:
        return result('arrangement_cover_open', complete=False)
    if not cover['cases']:
        raise ValueError('an open arrangement cover must retain a scope')

    for index, candidate in enumerate(cover['cases']):
        fixed = frozenset(candidate['required'])
        banned = frozenset(candidate['forbidden'])
        if not state['required'] <= fixed or not state['forbidden'] <= banned:
            raise ValueError('arrangement price omits an inherited constraint')
        report = dict(ordinal=index, initial=_case(fixed, banned), status='untried', excluded=False, rounds=[])
        traces.append(report)
        if index >= settings['pricing_cases'] or not work.left:
            continue
        scoped = dict(state, required=fixed, forbidden=banned)
        caps = dict(state['caps'])
        for b in budgets:
            caps[b.sites] = min(caps.get(b.sites, target), b.maximum)
        scoped['caps'] = caps
        allowed = budgets
        status = 'open'
        concluded = False
        for _ in range(settings['pricing_rounds'] or 1):
            if inconsistent(scoped['required'], scoped['forbidden']):
                status, concluded = 'inconsistent', True
                break
            cap = min(settings['model_work'], work.left)
            if not cap:
                status = 'work_cap'
                break
            layer = []
            if settings['geometry'] and settings['pricing_rounds'] and anchor is not None and scoped.get('reprice'):
                scoped, allowed, concluded, geometry = reprice_branch(scoped, target, anchor, allowed,
                    BRANCH | {'model_work': cap})
                geometry_work += geometry['pricing_work']
                work.take(geometry.get('model_work', 0))
                layer.append(dict(method='geometry', **geometry))
                status = geometry['status']
                if concluded:
                    report['rounds'].append(layer)
                    break
            cap = min(settings['model_work'], work.left)
            if not cap:
                status = 'work_cap'
                report['rounds'].append(layer)
                break
            local = Work(cap)
            check = score_budget(scoped, target, local, equalities=equalities)
            work.take(cap-local.left)
            layer.append(dict(method='ledger', work=cap-local.left, totals=check.totals,
                              model=check.model['status'], status=check.reason))
            report['rounds'].append(layer)
            status = check.reason
            if check.excluded:
                concluded = True
                break
            if check.model['status'] == 'work_cap':
                status = 'model_cap'
                break
            if not check.budgets or status == 'work_cap' or not settings['pricing_rounds']:
                break
            narrowed, moves = tighten_singletons(scoped, check.budgets)
            allowed = check.budgets
            if not moves:
                break
            if narrowed['required'] != scoped['required'] or narrowed['forbidden'] != scoped['forbidden']:
                checked = layer[-1]
                checked['forced'] = moves
                scoped = narrowed
        report.update(status=status, excluded=concluded,
                      final=_case(scoped['required'], scoped['forbidden']))
    complete = all(row['status'] not in ('untried', 'work_cap', 'model_cap') for row in traces)
    excluded = complete and all(row['excluded'] for row in traces)
    return result('excluded' if excluded else 'open' if complete else 'pricing_open', complete=complete,
                  excluded=excluded)


def study_arrangements(state, target, budgets, work, *, equalities=(), limits=None, priority=()):
    budgets = tuple(budgets)
    cover = arrangement_cover(state, budgets, work, limits=limits, priority=priority)
    pricing = reprice_arrangements(state, target, budgets, cover, work, equalities=equalities, limits=limits)
    return plain(dict(status=pricing['status'], excluded=pricing['excluded'], cover=cover, pricing=pricing))
