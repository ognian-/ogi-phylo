"""Derive small topology case covers from a checked disjoint surplus model.

A binary original coordinate at score one displays its oriented split.
Omitting that split spends at least one unit above its floor. Independent
original coordinates add even when several coordinates name the same split.
Subtracting a checked surplus on the unselected blocks limits simultaneous
omissions. Each omission case can use a laminar scaffold and optional
projected-floor languages instead of enumerating its refinements.
"""

from collections import defaultdict
from dataclasses import dataclass
from fractions import Fraction
from itertools import combinations

from forced_block_bounds import ReplayLimit, Work
from integer_surplus import caps, check_model
from split_proof import conflict


class _CaseCap(Exception):
    pass


def _integer(value):
    if type(value) not in (int, Fraction) or value < 0 or int(value) != value:
        raise ValueError('disjoint model needs nonnegative integral prices')
    return int(value)


def _scope(state, target, work):
    if state.get('proof_target') != target:
        raise ValueError('shared cover requires a checked scope for this cutoff')
    reference = state['reference_bit']
    if (type(reference) is not int or reference < 2 or reference & (reference - 1) or
            state['universe'] != 2 * reference - 1):
        raise ValueError('invalid named observation universe')
    named = reference - 1
    required = frozenset(state['required'])
    forbidden = frozenset(state['forbidden'])
    work.take(1 + len(required) + len(forbidden))
    if any(type(cut) is not int or cut <= 0 or cut & ~named or cut == named or cut.bit_count() < 2
           for cut in required | forbidden):
        raise ValueError('shared cover contains a foreign or trivial cut')
    return named, required, forbidden


def _model(state, work):
    model = state['model']
    ledgers = [ledger for ledger in state['ledgers'] if ledger.name == 'disjoint']
    if (len(ledgers) != 1 or ledgers[0].terms != model['terms'] or
            ledgers[0].residue != model['residue']):
        raise ValueError('shared cover model differs from its checked disjoint allocation')
    residue = _integer(model['residue'])
    original, scoped, occupied = [], [], set()
    for term in model['terms']:
        work.take(1 + len(term.support))
        if _integer(term.factor) != 1 or not term.support:
            raise ValueError('shared cover only uses unit disjoint original-coordinate charges')
        for site, slope in term.support:
            if type(site) is not int or site <= 0 or _integer(slope) != 1 or site in occupied:
                raise ValueError('overlapping or invalid original-coordinate ownership')
            occupied.add(site)
        lower = _integer(term.intrinsic)
        conditional = _integer(term.scoped)
        if lower > conditional:
            raise ValueError('scoped block floor weakens its intrinsic floor')
        original.append(lower)
        scoped.append(conditional)
    work.take(1 + len(model['ranks']) + len(model['clauses']))
    check_model(dict(floors=original, ranks=model['ranks'], clauses=model['clauses']))
    for clause in model['clauses']:
        if len(clause) == 1:
            (index, threshold), = clause
            scoped[index] = max(scoped[index], original[index] + threshold)
    return model, residue, original, scoped


def _candidates(state, named, required, forbidden, model, original, scoped, work, projected_floors):
    binary = defaultdict(list)
    projected = {}
    requested = frozenset(tuple(sorted(sites)) for sites in projected_floors)
    for index, term in enumerate(model['terms']):
        sites = term.sites
        if sites in requested:
            if len(sites) < 2:
                raise ValueError('use original binary cuts for singleton floor alternatives')
            projected[sites] = index
        if len(sites) != 1 or original[index] != 1 or scoped[index] != 1:
            continue
        groups = state['columns'].get(sites[0], ())
        if len(groups) != 2:
            continue
        a, b = groups
        if not a or not b or a & b or a | b != state['universe']:
            raise ValueError('binary coordinate does not partition the original observations')
        cut = a if not a & state['reference_bit'] else b
        work.take(1 + len(required))
        if cut.bit_count() < 2 or cut == named or cut in required:
            continue
        if cut in forbidden or any(conflict(cut, other) for other in required):
            # The incoming scoped floor already debits such an original split.
            # A weaker receipt may lack the debit, in which case skip the cut.
            continue
        binary[cut].append(index)
    if projected.keys() != requested:
        raise ValueError('projected shared floor has no checked disjoint term')
    return binary, projected


def _outside_model(model, original, scoped, selected, work):
    held = tuple(index for index in range(len(original)) if index not in selected)
    positions = {index: new for new, index in enumerate(held)}
    paid = [extra - base for base, extra in zip(original, scoped, strict=True)]
    ranks, clauses = [], []
    for left, right, rank in model['ranks']:
        work.take()
        if left in positions and right in positions:
            if (extra := rank - paid[left] - paid[right]) > 0:
                ranks.append((positions[left], positions[right], extra))
    for clause in model['clauses']:
        work.take()
        if all(index in positions and threshold > paid[index] for index, threshold in clause):
            clauses.append(tuple((positions[index], threshold - paid[index]) for index, threshold in clause))
    return dict(floors=[scoped[index] for index in held], ranks=ranks, clauses=clauses), held


def _surplus_floor(model, slack, work, model_work):
    if slack < 0:
        return 0, [], False
    from replay_combined import model_excludes

    amount = min(model_work, work.left)
    meter = Work(amount)
    lower, upper = 0, min(slack + 1, sum(caps(model)))
    probes = []
    try:
        while lower < upper:
            minimum = (lower + upper + 1) // 2
            before = meter.left
            try:
                excluded = model_excludes(model, minimum - 1, meter)
            except ReplayLimit:
                probes.append(dict(budget=minimum - 1, status='work_cap', work=before - meter.left))
                break
            probes.append(dict(budget=minimum - 1, status='excluded' if excluded else 'allocation',
                               work=before - meter.left))
            if excluded:
                lower = minimum
            else:
                upper = minimum - 1
    finally:
        work.take(amount - meter.left)
    return lower, probes, lower == upper and lower <= slack


def _omissions(options, slack, cap, work):
    if not cap:
        raise _CaseCap
    outputs = [(frozenset(), slack)]
    for index, debit in enumerate(options):
        extent = len(outputs)
        for earlier in range(extent):
            work.take()
            selected, remaining = outputs[earlier]
            if debit <= remaining:
                if len(outputs) == cap:
                    raise _CaseCap
                outputs.append((selected | {index}, remaining - debit))
    return outputs


def derive_shared_cover(state, target, work, *, case_cap=256, model_work=2_000_000, projected_floors=()):
    """Use a fresh checked disjoint allocation to cover all scores <= target.

    ``proof_target`` binds the replayed scope, the priced charges and any
    simplified clauses to the current target. Model proof premises come from
    ``fresh_native``. This function validates disjoint coordinate ownership
    and only combines ranks and clauses on the complementary terms.
    """
    for value in (target, case_cap, model_work):
        if type(value) is not int or value < 0:
            raise ValueError('invalid shared cutoff or allowance')
    start = work.left
    report = dict(target=target, complete=False, excluded=False, cases=[], status='work_cap')
    try:
        named, required, forbidden = _scope(state, target, work)
        report.update(named=named, required=tuple(sorted(required)), forbidden=tuple(sorted(forbidden)))
        work.take(len(required) * (len(required) - 1) // 2)
        if required & forbidden or any(conflict(a, b) for a, b in combinations(sorted(required), 2)):
            report.update(complete=True, excluded=True, status='empty_scope')
        elif state['model'] is None:
            report.update(status='model_unavailable')
        else:
            model, residue, original, scoped = _model(state, work)
            binary, projected = _candidates(state, named, required, forbidden, model, original, scoped, work,
                                            projected_floors)
            cuts = tuple(sorted(binary))
            groups = tuple(sorted(projected))
            selected = set(projected.values()) | {slot for slots in binary.values() for slot in slots}
            weights = tuple(len(binary[cut]) for cut in cuts) + (1,) * len(groups)
            outside, slots = _outside_model(model, original, scoped, selected, work)
            base = residue + sum(scoped)
            external_floor, probes, exact = _surplus_floor(outside, target - base, work, model_work)
            slack = target - base - external_floor
            report.update(base=base, outside_floor=external_floor, outside_exact=exact, slack=slack,
                          probes=probes, selected_binary_slots=len(selected) - len(groups),
                          binary=tuple((cut, tuple(binary[cut])) for cut in cuts),
                          projected=tuple((sites, projected[sites], scoped[projected[sites]]) for sites in groups),
                          outside=dict(slots=slots, ranks=tuple(outside['ranks']), clauses=tuple(outside['clauses'])))
            cases = []
            if slack >= sum(weights):
                # This allocation gives no useful shared restriction.
                if not case_cap:
                    raise _CaseCap
                cases.append(dict(required=tuple(sorted(required)), forbidden=tuple(sorted(forbidden)),
                                  omitted=(), floors=(), relaxed_floors=()))
            elif slack >= 0:
                for omitted, _ in _omissions(weights, slack, case_cap, work):
                    marked = frozenset(cut for index, cut in enumerate(cuts) if index in omitted)
                    must = required | (frozenset(cuts) - marked)
                    work.take(1 + len(must) * (len(must) - 1) // 2)
                    if any(conflict(a, b) for a, b in combinations(sorted(must), 2)):
                        continue
                    floors = tuple((sites, scoped[projected[sites]]) for index, sites in enumerate(groups, len(cuts))
                                   if index not in omitted)
                    relaxed = tuple(sites for index, sites in enumerate(groups, len(cuts)) if index in omitted)
                    cases.append(dict(required=tuple(sorted(must)), forbidden=tuple(sorted(forbidden | marked)),
                                      omitted=tuple(sorted(marked)), floors=floors, relaxed_floors=relaxed))
            report.update(complete=True, excluded=not cases, cases=cases,
                          status='covered' if cases else 'excluded')
    except ReplayLimit:
        report['status'] = 'work_cap'
    except _CaseCap:
        report['status'] = 'case_cap'
    report['work'] = start - work.left
    return report


@dataclass(frozen=True)
class _Empty:
    named: int
    complete = True
    exact = True
    root = None


def shared_cover_language(state, cover, work, *, floor_languages=None, index_cap=50_000):
    """Compose a sealed case cover with supplied complete floor languages."""
    from laminar_full_chart import intersect_language, scaffold_language, union_language

    if not cover['complete']:
        raise ValueError('shared cutoff cover is still open')
    named, required, forbidden = _scope(state, cover['target'], work)
    if cover['named'] != named or cover['required'] != tuple(sorted(required)) or cover['forbidden'] != tuple(sorted(forbidden)):
        raise ValueError('shared cutoff case belongs to another named scope')
    floor_languages = floor_languages or {}
    alternatives = []
    for case in cover['cases']:
        work.take()
        scaffold = scaffold_language(named, case['required'], case['forbidden'], work)
        languages = []
        for sites, floor in case['floors']:
            grammar = floor_languages.get((sites, floor))
            if grammar is None or not grammar.complete:
                raise ValueError('shared cover needs a complete matched projection-floor language')
            languages.append(grammar)
        alternatives.append(intersect_language(named, (scaffold, *languages), index_cap=index_cap)
                            if languages else scaffold)
    if not alternatives:
        return _Empty(named)
    if len(alternatives) == 1:
        return alternatives[0]
    return union_language(named, alternatives)
