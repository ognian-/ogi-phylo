"""Continue a checked topology cutoff with coherent projected and full charts."""

import argparse
from collections import defaultdict
from dataclasses import asdict, dataclass, replace
from fractions import Fraction
import json
from pathlib import Path
from types import SimpleNamespace

from cutoff_hybrid_proof import Price, candidate_order, load_selected_proofs, pin, scopes
from forced_block_bounds import ReplayLimit, Work
from split_frontier import record, scope
from split_proof import conflict


def ceil(value):
    return -(-value.numerator // value.denominator)


@dataclass(frozen=True)
class TermCharge:
    """One paid original-coordinate term, with optional uniform support."""

    label: str
    support: tuple
    factor: Fraction
    intrinsic: Fraction
    scoped: Fraction

    @property
    def sites(self):
        return tuple(sorted(site for site, _ in self.support))

    @property
    def uniform(self):
        coefficients = {slope for _, slope in self.support}
        if len(coefficients) == 1:
            return self.factor * next(iter(coefficients))
        return None

    @property
    def original(self):
        if (unit := self.uniform) is not None:
            return ceil(self.intrinsic / unit)
        return None

    def scoped_charge(self, proved):
        if (unit := self.uniform) is not None:
            return max(self.scoped, unit * proved.get(self.sites, 0), unit * self.original)
        return self.scoped


@dataclass(frozen=True)
class ChargeLedger:
    name: str
    residue: Fraction
    terms: tuple

    def lower(self, proved):
        return self.residue + sum(term.scoped_charge(proved) for term in self.terms)


@dataclass(frozen=True)
class ProjectionBudget:
    sites: tuple
    intrinsic: int
    lower: int
    maximum: int
    labels: tuple


def allowances(ledgers, target, proved, extra_caps=None):
    """Apply each checked rational allocation separately to the same TOTAL."""
    extra_caps = extra_caps or {}
    groups = defaultdict(list)
    totals = {ledger.name: ledger.lower(proved) for ledger in ledgers}
    for ledger in ledgers:
        slack = target - totals[ledger.name]
        for term in ledger.terms:
            if (unit := term.uniform) is None:
                continue
            paid = term.scoped_charge(proved)
            groups[term.sites].append((term.original, ceil(paid / unit),
                                       (paid + slack) // unit, term.label))
    budgets = []
    for sites, rows in groups.items():
        intrinsic = max(row[0] for row in rows)
        lower = max(row[1] for row in rows)
        maximum = min(min(row[2] for row in rows), extra_caps.get(sites, target))
        budgets.append(ProjectionBudget(sites, intrinsic, lower, maximum,
                                        tuple(row[3] for row in rows)))
    return totals, budgets


def hybrid_charges(groups, ledgers, price, required, forbidden):
    detail = price.evaluate(required, forbidden, True, floors=True)
    singletons = price.site_pricing.prices(required, forbidden, deep=True)
    result = []
    for ledger in ledgers:
        residue = sum(Fraction(units, ledger.scale) * singletons[site]
                      for site, units in ledger.residual.items())
        original_residue = sum(Fraction(units, ledger.scale) * groups.study.floors[site]
                               for site, units in ledger.residual.items())
        deltas = {name: Fraction(delta) for name, delta in detail['raised_terms'][ledger.name]}
        terms = []
        for term in ledger.terms:
            if term.weight:
                initial = term.weight * term.absolute
                terms.append(TermCharge(term.name, term.support, term.weight, initial,
                                        initial + deltas.get(term.name, Fraction())))
        if original_residue + sum(term.intrinsic for term in terms) != ledger.exact:
            raise ValueError('reconstructed coordinate allocation differs from its checked ledger')
        result.append(ChargeLedger(ledger.name, residue, tuple(terms)))
    return tuple(result)


def fresh_hybrid(prior, target, limits):
    """Replay original-coordinate ledgers and derive implications at this target."""
    pinned = json.loads(prior.read_bytes())
    basis, groups, ledgers, inputs = load_selected_proofs(
        *(Path(pinned['inputs'][key]['path']) for key in ('frozen', 'archived', 'ranked')))
    if pinned['inputs'] != inputs or pinned['receipt_inputs'] != basis.pins:
        raise ValueError('hybrid original-coordinate proof inputs changed')
    starting = max(basis.unconditional, *(ledger.lower for ledger in ledgers))
    if not starting <= target < basis.upper:
        raise ValueError('fresh target is outside the checked hybrid proof bracket')
    price = Price(basis, groups, ledgers, limits['palette_work'], starting)
    order = candidate_order(basis, ledgers)
    prior_masks = set()
    for trial in pinned['trials']:
        if trial['target'] < target:
            old_required, old_forbidden = scopes(trial['stages'][-1]['result'])
            prior_masks.update(old_required | old_forbidden)
    # Historical masks only order fresh checks. No old scope is adopted.
    order = tuple(sorted(order, key=lambda mask: mask not in prior_masks))
    required = forbidden = frozenset()
    stages = []
    for deep in (False, True):
        stage = record(basis, lambda must, ban: price.evaluate(must, ban, deep), target,
                       required, forbidden, order, rounds=limits['scope_rounds'], checks=limits['scope_checks'])
        stages.append(stage)
        required, forbidden = scopes(stage['result'])
        print('hybrid scope', target, 'deep' if deep else 'shallow', len(required), len(forbidden),
              stage['result']['status'], flush=True)
        if stage['result']['excludes_target']:
            break
    excluded = stages[-1]['result']['excludes_target']
    ledger = () if excluded else hybrid_charges(groups, ledgers, price, required, forbidden)
    return dict(columns=basis.columns, reference_bit=basis.reference_bit, universe=basis.universe,
                required=required, forbidden=forbidden, lower=starting, upper=basis.upper, excluded=excluded,
                ledgers=ledger, caps={}, model=None,
                evidence=dict(kind='fresh_hybrid_scope', prior=pin(prior), inputs=inputs,
                                                       stages=stages, palette_work=price.site_pricing.used,
                                                       historical_proposals=len(prior_masks)))


def native_charges(basis, structure, weighted, pricing, required, forbidden):
    """Recover disjoint and selected overlapping prices from the checked native receipt."""
    singles = pricing.sites(required, forbidden, True)
    ledgers = []

    def scoped(sites, original):
        if len(sites) <= 32:
            return pricing.groups(sites, original, required, forbidden, True)
        return pricing.wide_price(sites, original, required, forbidden, True)

    if structure:
        terms = []
        covered = set()
        for block in structure.blocks:
            sites = tuple(sorted(block.coordinates))
            original = Fraction(block.lower)
            terms.append(TermCharge(f'block:{block.index}', tuple((site, Fraction(1)) for site in sites),
                                    Fraction(1), original, Fraction(scoped(sites, block.lower))))
            covered.update(sites)
        ledgers.append(ChargeLedger('disjoint', Fraction(sum(price for site, price in singles.items()
                                                           if site not in covered)), tuple(terms)))
    if weighted:
        residue = sum((1 - weighted.packing.loads.get(site, 0)) * price for site, price in singles.items())
        terms = []
        for index, allocation in weighted.selected.items():
            if not allocation:
                continue
            row = weighted.inequalities[index]
            absolute = row.excess + sum(basis.singleton.get(site, 0) * slope for site, slope in row.coefficients)
            conditional = max(absolute, sum(singles.get(site, 0) * slope for site, slope in row.coefficients))
            factors = {slope for _, slope in row.coefficients}
            if len(factors) == 1:
                factor, = factors
                sites = tuple(site for site, _ in row.coefficients)
                conditional = max(conditional, factor * scoped(sites, ceil(absolute / factor)))
            terms.append(TermCharge(f'weight:{index}', row.coefficients, allocation,
                                    allocation * absolute, allocation * conditional))
        ledgers.append(ChargeLedger('weighted', residue, tuple(terms)))
    return tuple(ledgers)


def fresh_native(receipt_path, source, target, limits, *, keep_pricer=False):
    """Cold-replay native observations and recheck only facts scoped to this cutoff."""
    from replay import native, parse_tree, scaffold_floors, verify
    from replay_combined import (ObservationBasis, ScopedPricing, split_rows, verify_reprice,
                                 verify_structural, verify_weighted)
    from repl import receipt

    args = SimpleNamespace(receipt=receipt_path, source=source, source_name='S', witness=None, observations=None,
                           identity_parser=None, plan=None, work=limits['replay_work'], cover_groups=8192)
    checked_lower, checked_upper, unresolved = verify(args)
    if unresolved or checked_lower is None or checked_upper is None:
        raise ValueError(f'native source proof did not complete independent replay: {unresolved}')
    if target > checked_upper:
        raise ValueError('fresh target exceeds the checked native upper endpoint')
    header, rows = receipt(receipt_path.read_text())
    graph = native(source)
    selected = parse_tree(graph, rows['topology_certify_choice'], header['source_sha256'])
    combined = split_rows(rows)
    work = Work(limits['replay_work'])
    basis = ObservationBasis(selected[0], graph.reference.upper(), work)
    structure, structural_floor = verify_structural(header, combined, basis)
    weighted, weighted_floor = verify_weighted(header, combined, basis, structure)
    _, checked_scopes = verify_reprice(header, combined, basis, structure, weighted, scaffold_floors,
                                      max(structural_floor, weighted_floor, min(checked_lower, target)))
    matching = [index for index, row in checked_scopes.items() if row[0] == target]
    required = forbidden = frozenset()
    if matching:
        index = matching[-1]
        _, required, forbidden = checked_scopes[index][:3]
        method = 'replayed_native_cutoff'
    else:
        index = None
        method = 'unrestricted'
        # A legacy cutoff proved each of these original split implications
        # before its independently replayed complete refinement. Restrict its
        # reuse to this exact budget, including the d9 oracle run.
        legacy = [row for row in rows['topology_certify_split'] if row['domain'] == 'full' and row['target'] == target]
        if legacy:
            required = frozenset(basis.original_cut(row['site']) for row in legacy)
            method = 'replayed_native_legacy_cutoff'
    cap = {}
    if structure and structure.binding_score == target and structure.binding_maxima:
        cap.update((tuple(sorted(block.coordinates)), block.lower + maximum)
                   for block, maximum in zip(structure.blocks, structure.binding_maxima, strict=True))
    required, forbidden = frozenset(required), frozenset(forbidden)
    # Reprice in the independently checked original-coordinate ownership.
    pricing = ScopedPricing(basis, structure, weighted, scaffold_floors)
    ledgers = native_charges(basis, structure, weighted, pricing, tuple(sorted(required)), forbidden)
    print('native scope', target, method, len(required), len(forbidden), flush=True)
    model = None
    if structure:
        disjoint, = (ledger for ledger in ledgers if ledger.name == 'disjoint')
        clauses = []
        for clause, (kind, first, second) in zip(structure.clauses, structure.clause_evidence, strict=True):
            if kind == 1 and first == second:
                if first in required:
                    clause = clause[1:]
                elif first in forbidden or any(conflict(first, cut) for cut in required):
                    clause = clause[:1]
            clauses.append(clause)
        model = dict(terms=disjoint.terms, residue=int(disjoint.residue),
                     ranks=structure.ranks, clauses=tuple(clauses))
    state = dict(columns=basis.active, reference_bit=basis.reference_bit, universe=basis.universe,
                required=required, forbidden=forbidden, lower=checked_lower, upper=checked_upper,
                excluded=False, ledgers=ledgers, caps=cap, model=model,
                evidence=dict(kind=method, attempt=index, receipt=pin(receipt_path), source=pin(source),
                              additional_replay_work=limits['replay_work'] - work.left))
    if keep_pricer:
        def reprice(must, ban):
            start = work.left
            try:
                ledgers = native_charges(basis, structure, weighted, pricing, tuple(sorted(must)), ban)
            except ReplayLimit:
                return (), start - work.left
            return ledgers, start - work.left

        state['reprice'] = reprice
    return state


def disjoint_excludes(model, proved, cutoff, work, extra=None):
    """Use checked additive and threshold constraints on the same allocation."""
    from replay_combined import model_excludes

    work.take(1 + len(model['terms']) + len(model['ranks']) + len(model['clauses']))
    terms = model['terms']
    originals = [term.original for term in terms]
    scoped = [int(term.scoped_charge(proved)) - original for term, original in zip(terms, originals, strict=True)]
    if extra:
        index, mandatory = extra
        scoped[index] = max(scoped[index], mandatory - originals[index])
    for clause in model['clauses']:
        if len(clause) == 1:
            (index, mandatory), = clause
            scoped[index] = max(scoped[index], mandatory)
    budget = cutoff - model['residue'] - sum(originals) - sum(scoped)
    ranks = [(a, b, delta) for a, b, rank in model['ranks'] if (delta := rank - scoped[a] - scoped[b]) > 0]
    clauses = []
    for clause in model['clauses']:
        shifted = tuple((index, value - scoped[index]) for index, value in clause)
        if all(value > 0 for _, value in shifted):
            clauses.append(shifted)
    return model_excludes(dict(floors=[a + b for a, b in zip(originals, scoped, strict=True)],
                               ranks=ranks, clauses=clauses), budget, work)


def tighten_cap(model, slot, budget, proved, cutoff, work):
    low, high = budget.lower, budget.maximum
    probes = []
    while low < high:
        middle = (low + high + 1) // 2
        before = work.left
        try:
            excluded = disjoint_excludes(model, proved, cutoff, work, (slot, middle))
        except ReplayLimit:
            probes.append(dict(score=middle, status='work_cap', work=before - work.left))
            break
        probes.append(dict(score=middle, status='excluded' if excluded else 'allocation', work=before - work.left))
        if excluded:
            high = middle - 1
        else:
            low = middle
    return high, probes


def projection(columns, sites, universe, work):
    """Compile named observation genotypes in the selected original columns."""
    rows = {0: universe}
    for offset, site in enumerate(sites):
        groups = columns.get(site, (universe,))
        work.take(1 + len(rows) * len(groups))
        rows = {before | allele << (2 * offset): part for before, old in rows.items()
                for allele, names in enumerate(groups) if (part := old & names)}
    return rows


def grammar_networks(catalogue, cells, work, limit):
    """Stream exact placements or representatives of the same cut behavior."""
    from connector_signatures import SearchLimit
    from laminar_port_grammar import PortLimit

    remaining = limit
    try:
        for family in catalogue.families:
            operation = family.scope_networks if cells is not None else family.networks
            positional = (cells, work) if cells is not None else (work,)
            for graph in operation(*positional, placement_limit=remaining):
                remaining -= 1
                yield graph
    except SearchLimit as stop:
        raise PortLimit(str(stop)) from stop


def cut_languages(state, budget, limits, work):
    from laminar_near_floor import iter_connector_realizations, scope_attachment_cells
    from laminar_port_grammar import compile_network_languages

    sites = budget.sites
    before = work.left
    rows = projection(state['columns'], sites, state['universe'], work)
    # A complete prefix can strengthen the numerical ledger. It becomes a
    # chart restriction only after covering every allowed score.
    maximum = min(budget.maximum, budget.intrinsic + limits['score_slack'])
    if maximum < budget.lower:
        return budget.lower, None, (), dict(status='score_slack_cap', work=before - work.left,
                                          genotypes=len(rows), scores=[])
    catalogues = iter_connector_realizations(rows, len(sites), state['universe'], budget.intrinsic, maximum, work,
                                              vertex_limit=limits['catalog_vertices'], network_limit=limits['networks'],
                                              prefix_limit=limits['prefixes'], placement_limit=limits['placements'],
                                              normalize_floor=True, expand_placements=False)
    languages, scores = [], []
    sealed = maximum == budget.maximum
    strongest = budget.lower
    scored_cells = None
    for family in catalogues:
        if family.score < budget.lower:
            continue
        row = dict(score=family.score, numeric_families=len(family.families),
                   catalogue_work=family.work, status=family.reason)
        scores.append(row)
        if not family.complete:
            sealed = False
        if family.families:
            reduced = limits['attachment_representatives'] and any(len(case.genomes) != len(set(case.genomes))
                                                                   for case in family.families)
            if reduced and scored_cells is None:
                try:
                    scored_cells = scope_attachment_cells(state['universe'], state['required'], state['forbidden'], work)
                except ReplayLimit:
                    row['status'] = 'work_cap'
                    sealed = False
                    break
            networks = grammar_networks(family, scored_cells if reduced else None, work, limits['placements'])
            language = compile_network_languages(networks, state['required'], state['forbidden'], work,
                                                 catalog_complete=family.complete, trial_limit=limits['edge_trials'],
                                                 tree_limit=limits['port_trees'], state_limit=limits['port_states'])
            row.update(status=language.reason, port=asdict(language.metrics), representative_only=bool(reduced))
            if language.root is not None:
                languages.append(language)
                if reduced or not language.complete:
                    sealed = False
                row['status'] = 'surviving' if language.complete else language.reason
                continue
            if not language.complete:
                sealed = False
                continue
        elif not family.complete:
            continue
        row['status'] = 'empty'
        if family.score == strongest:
            strongest += 1
    if strongest > budget.maximum:
        status = 'excluded'
    elif sealed:
        status = 'covered'
    else:
        status = 'open'
    return strongest, tuple(languages) if sealed else None, tuple(languages), dict(
        status=status, work=before - work.left, genotypes=len(rows), scores=scores)


def targeted_projections(state, target, limits):
    proved = {}
    totals, budgets = allowances(state['ledgers'], target, proved, state['caps'])
    model = state['model']
    slots = {term.sites: i for i, term in enumerate(model['terms'])} if model else {}
    model_meter = Work(limits['model_work'])
    connector_meter = Work(limits['connector_work'])
    groups, product, members = [], [], []
    chosen = sorted((budget for budget in budgets if 1 < len(budget.sites) <= 32),
                    key=lambda budget: (budget.maximum - budget.lower, len(budget.sites),
                                        budget.intrinsic, budget.sites))[:limits['groups']]
    excluded = any(price > target for price in totals.values()) or any(b.lower > b.maximum for b in budgets)
    for offer in chosen:
        if excluded or not connector_meter.left:
            break
        current = next(budget for budget in budgets if budget.sites == offer.sites)
        probes = []
        if current.sites in slots and model_meter.left:
            maximum, probes = tighten_cap(model, slots[current.sites], current, proved, target, model_meter)
            current = replace(current, maximum=maximum)
        allowed_work = min(limits['group_work'], connector_meter.left)
        local = Work(allowed_work)
        try:
            lower, available, known, report = cut_languages(state, current, limits, local)
        except ReplayLimit:
            lower, available, known = current.lower, None, ()
            report = dict(status='work_cap', work=allowed_work - local.left, scores=[])
        connector_meter.take(allowed_work - local.left)
        elementary = dict(asdict(current), integer_probes=probes, family=report, proved_lower=lower)
        groups.append(elementary)
        if available and len(product) < limits['products']:
            product.append((current, available))
        elif known and len(members) < limits['products']:
            members.append((current, known))
        if lower > current.lower:
            proved[current.sites] = lower
            totals, budgets = allowances(state['ledgers'], target, proved, state['caps'])
        excluded = (lower > current.maximum or any(price > target for price in totals.values()) or
                    any(budget.lower > budget.maximum for budget in budgets))
        if not excluded and model and model_meter.left and lower > current.lower:
            try:
                excluded = disjoint_excludes(model, proved, target, model_meter)
            except ReplayLimit:
                pass
        print('projection', current.labels, current.lower, current.maximum, lower, report['status'], flush=True)
    metrics = dict(excluded=excluded, model_work=limits['model_work'] - model_meter.left,
                   connector_work=limits['connector_work'] - connector_meter.left,
                   totals={name: str(price) for name, price in totals.items()}, groups=groups,
                   candidate_count=len(budgets), final_allowances=[asdict(b) for b in budgets])
    return metrics, product, members


class KnownMembers:
    """The valid compiled roots of an incomplete scope, for attainment only."""

    complete = True
    exact = True

    def __init__(self, language):
        self.root = language.root
        self.cover = language.cover
        self.branches = language.branches
        self.branches_for = language.branches_for
        self.branch_partitions = language.branch_partitions


def score_cases(state, target, product, members, limits, *, next_score=False):
    from laminar_full_chart import (intersect_language, scaffold_language, score_basis_from_columns,
                                   score_full_language, union_language)

    preparation = Work(limits['chart_work'])
    named = state['reference_bit'] - 1
    cases = {}
    try:
        basis = score_basis_from_columns(state['columns'], state['reference_bit'], preparation)
        scaffold = scaffold_language(named, state['required'], state['forbidden'], preparation)
    except ReplayLimit:
        return dict(preparation_work=limits['chart_work'] - preparation.left, cases={}, status='work_cap')
    variants = [('scaffold', scaffold)]
    selected = product[:limits['products']]
    if selected:
        languages = tuple(union_language(named, group) for _, group in selected)
        variants.append(('connector_product', intersect_language(named, (*languages, scaffold),
                                                                 index_cap=limits['product_index'])))
    if members:
        known = tuple(union_language(named, (KnownMembers(language) for language in group)) for _, group in members)
        variants.append(('connector_witness', intersect_language(named, (*known, scaffold),
                                                                 index_cap=limits['product_index'])))
    if next_score:
        variants.append(('scaffold_attainment', scaffold))
    for label, grammar in variants:
        cutoff = target + (label == 'scaffold_attainment')
        used = Work(limits['chart_work'])
        result = score_full_language(basis, grammar, cutoff, used, production_cap=limits['chart_productions'],
                                     join_cap=limits['chart_joins'], row_cap=limits['chart_rows'],
                                     cell_cap=limits['chart_rows'], find_any=True)
        if label == 'connector_witness' and not result['attained']:
            result.update(search_status=result['status'], status='witness_open', complete=False, excluded=False)
        cases[label] = result
        print('full chart', label, cutoff, result['status'], result.get('work'), flush=True)
    return dict(preparation_work=limits['chart_work'] - preparation.left, cases=cases,
                projected_groups=[list(row.sites) for row, _ in selected],
                witness_groups=[list(row.sites) for row, _ in members])


def experiment(state, target, limits, *, next_score=False):
    projections, product, members = targeted_projections(state, target, limits)
    chart = score_cases(state, target, product, members, limits, next_score=next_score)
    closed = (state['excluded'] or projections['excluded'] or
              any(report['excluded'] for tag, report in chart['cases'].items()
                  if tag in ('scaffold', 'connector_product')))
    lower = max(state['lower'], target + 1 if closed else state['lower'])
    possible = [report['score'] for report in chart['cases'].values() if report['attained']]
    upper = min(state['upper'], *possible) if possible else state['upper']
    if lower > upper:
        raise ValueError('a reported cutoff exclusion contradicts checked score-only attainment')
    return dict(kind='laminar_cutoff_continuation_v1', target=target, lower=lower, upper=upper,
                decision='excluded' if closed else 'attained' if any(value <= target for value in possible) else 'open',
                scope=scope(state['required'], state['forbidden']), evidence=state['evidence'],
                projected=projections, chart=chart, limits=limits,
                observations=dict(named=state['reference_bit'].bit_length()-1, columns=len(state['columns'])))


LIMITS = dict(replay_work=1_000_000_000, palette_work=25_000_000, scope_rounds=2, scope_checks=1000,
              groups=12, model_work=2_000_000, connector_work=6_000_000, group_work=600_000,
              score_slack=3, networks=3_000, catalog_vertices=7_000, prefixes=50_000, placements=1_500,
              attachment_representatives=1, edge_trials=1_500, port_trees=1_500, port_states=8_000,
              products=4, product_index=6_000,
              chart_work=4_000_000, chart_productions=18_000, chart_joins=80_000, chart_rows=18_000)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('target', type=int)
    parser.add_argument('output', type=Path)
    modes = parser.add_mutually_exclusive_group(required=True)
    modes.add_argument('--hybrid', type=Path, help='comparison receipt with checked original ledger input pins')
    modes.add_argument('--native-receipt', type=Path, help='independently replayable fresh Source receipt')
    parser.add_argument('--source', type=Path, help='native Source protobuf')
    parser.add_argument('--verify', type=Path, help='regenerate the experiment and compare the entire receipt')
    parser.add_argument('--next-score', action='store_true', help='also test attainment at target + 1 within this scope')
    for key, value in LIMITS.items():
        parser.add_argument('--' + key.replace('_', '-'), type=int, default=value)
    args = parser.parse_args()
    limits = {key: getattr(args, key) for key in LIMITS}
    if args.target < 0 or min(limits.values()) < 0:
        parser.error('cutoff and work allowances must be nonnegative')
    if args.hybrid:
        if args.source:
            parser.error('--hybrid already pins its Source observation input')
        state = fresh_hybrid(args.hybrid, args.target, limits)
    elif args.source:
        state = fresh_native(args.native_receipt, args.source, args.target, limits)
    else:
        parser.error('--native-receipt requires --source')
    result = experiment(state, args.target, limits, next_score=args.next_score)
    rendered = json.dumps(result, indent=2) + '\n'
    if args.verify and rendered != args.verify.read_text():
        raise ValueError('cold topology proof continuation differs')
    with args.output.open('x') as out:
        out.write(rendered)
    print(result['decision'], result['lower'], result['upper'], flush=True)


if __name__ == '__main__':
    main()
