"""Reprice checked weighted column terms at an inclusive topology cutoff."""

import argparse
from dataclasses import asdict
from fractions import Fraction
from functools import lru_cache
from itertools import combinations, product
import json
from math import lcm
from pathlib import Path

from forced_block_bounds import ReplayLimit, Work, strengthen_block
from genome_repeat_bound import RepeatedGenomeFloors
from near_cutoff import Block, load_near_cutoff, pin, split_cells
from partition_search import replay_partition
from replay import scaffold_floors
from split_frontier import record, scope
from split_proof import conflict
from weighted_column_proof import ceil_fraction, replay_weighted_columns


class PalettePricing:
    """Price original columns using a required scaffold and banned binary splits."""

    def __init__(self, basis, work_limit):
        if work_limit < 0:
            raise ValueError('negative palette allowance')
        self.basis = basis
        self.work = Work(work_limit)
        self.work_limit = work_limit
        self.capped = self.completed = 0
        self.singletons = {site: len(states) - 1 for site, states in basis.columns.items()}
        self.binary = {site: next(state for state in states if not state & basis.reference_bit)
                       for site, states in basis.columns.items() if len(states) == 2}
        self._palette = lru_cache(maxsize=256)(self._checked_palette)

    @property
    def used(self):
        return self.work_limit - self.work.left

    def _checked_palette(self, required):
        columns = self.basis.columns
        prices = scaffold_floors(list(columns.values()), required, self.basis.universe.bit_count(), self.work)
        self.completed += 1
        return dict(zip(columns, prices, strict=True))

    def palette(self, required):
        """Return the checked scaffold prices or None when the allowance runs out."""
        try:
            return self._palette(tuple(sorted(set(required))))
        except ReplayLimit:
            self.capped += 1
            return None

    def apply(self, required, forbidden, palette):
        prices = (self.singletons if palette is None else palette).copy()
        for site, mask in self.binary.items():
            if mask in forbidden or any(conflict(mask, split) for split in required):
                prices[site] = max(prices[site], 2)
        return prices

    def prices(self, required, forbidden, deep=False):
        return self.apply(required, forbidden, self.palette(required) if deep else None)


def project_term(basis, index, row):
    sites = tuple(row['sites'])
    projected = {0: basis.universe}
    binary = []
    for slot, site in enumerate(sites):
        states = basis.columns[site]
        projected = {genome | (state << (2 * slot)): hit for genome, tips in projected.items()
                     for state, group in enumerate(states) if (hit := tips & group)}
        if len(states) == 2:
            split = next(group for group in states if not group & basis.reference_bit)
            binary.append((site, split, 3 << (2 * slot)))
    reference, = (genome for genome, tips in projected.items() if tips & basis.reference_bit)
    bridges = basis.blocks[row['anchor']].bridges if row['method'] == 'incumbent' else frozenset()
    return Block(index, sites, row['lower'], projected, reference, bridges, tuple(binary))


class WeightedSlate:
    """Keep the original rational coordinate capacities during every repricing."""

    def __init__(self, basis, receipt):
        self.basis = basis
        self.verified = replay_weighted_columns(basis, basis, receipt)
        self.rows = tuple(receipt['terms'])
        self.weights = tuple(Fraction(row['coefficient']) for row in self.rows)
        self.scale = lcm(*(weight.denominator for weight in self.weights))
        self.units = tuple(int(weight * self.scale) for weight in self.weights)
        self.terms = tuple(project_term(basis, index, row) for index, row in enumerate(self.rows))
        remaining = dict.fromkeys(basis.columns, self.scale)
        for term, units in zip(self.terms, self.units, strict=True):
            for site in term.coordinates:
                remaining[site] -= units
        if any(amount < 0 for amount in remaining.values()):
            raise ValueError('overallocated selected column proof')
        self.remaining = {site: amount for site, amount in remaining.items() if amount}
        self.repeat = RepeatedGenomeFloors(self.terms)

    def price(self, required, forbidden, cells, prices, scoped, deep, improved, detail):
        residue = sum(amount * prices[site] for site, amount in self.remaining.items())
        total = residue
        terms = []
        for term, row, coefficient, units in zip(self.terms, self.rows, self.weights, self.units, strict=True):
            individual = sum(prices[site] for site in term.coordinates)
            repeated = self.repeat(term, required, forbidden, cells)
            split_price = term.lower
            inherited = scoped.get(tuple(sorted(term.coordinates)), term.lower)
            marker = None
            if improved and len(term.coordinates) <= 32:
                split_price = self.basis._bound_block(term, required, forbidden, cells, deep)[0]
            if improved and row['method'] == 'markers':
                # The anchor and the markers are disjoint original coordinates.
                # A signature for the whole marked term is a competing price.
                anchor = self.basis.blocks[row['anchor']]
                anchor_price = max(self.basis._bound_block(anchor, required, forbidden, cells, deep)[0],
                                   scoped.get(tuple(sorted(anchor.coordinates)), anchor.lower))
                marker_price = sum(prices[site] for site in row['markers'])
                split_price = max(split_price, anchor_price + marker_price)
                marker = dict(anchor=anchor.index, anchor_value=anchor_price, marker_value=marker_price)
            price = max(individual, repeated, split_price, inherited)
            total += units * price
            if detail:
                terms.append(dict(term=term.index, sites=list(term.coordinates), method=row['method'],
                                  coefficient=str(coefficient), baseline=term.lower, palette=individual,
                                  repeat=repeated, split=split_price, inherited=inherited,
                                  marker=marker, lower=price))
        rational = Fraction(total, self.scale)
        result = dict(lower=max(self.verified['lower'], ceil_fraction(rational)), rational=str(rational))
        if detail:
            result.update(terms=terms, residual_floor=str(Fraction(residue, self.scale)),
                          residual=[dict(site=site, coefficient=str(Fraction(amount, self.scale)), floor=prices[site])
                                    for site, amount in self.remaining.items()])
        return result


class CutoffPricing:
    """Compare weighted and disjoint prices, with checked exact-group additions."""

    def __init__(self, basis, receipts, palette_work):
        if not receipts:
            raise ValueError('a selected weighted proof is required')
        self.basis = basis
        self.slates = tuple(WeightedSlate(basis, receipt) for receipt in receipts)
        self.palette = PalettePricing(basis, palette_work)
        self.repeat = RepeatedGenomeFloors(basis.blocks)
        self.scoped = []

    def certify_group(self, index, must, ban, catalog_work, signature_work):
        from near_floor_signatures import ExactFloorChecker

        block = self.basis.blocks[index]
        checker = ExactFloorChecker(block, self.basis.universe, catalog_work=catalog_work)
        result = checker.certificate(must, ban, Work(signature_work))
        sites = tuple(sorted(block.coordinates))
        if result['complete'] and result['excluded'] and result['floor'] > block.lower:
            self.scoped.append((sites, result['floor'], frozenset(must), frozenset(ban)))
        return dict(block=index, sites=list(sites), intrinsic=block.lower, catalog=asdict(checker.catalog),
                    catalog_work=checker.work, scope=scope(must, ban), check=result)

    def price(self, must, ban, deep=False, *, baseline=False, detail=False):
        if contradictory(must, ban):
            lower = self.basis.upper + 1
            return dict(lower=lower, contradiction=True) if detail else lower
        required = tuple(sorted(must))
        prices = self.palette.prices(required, ban, deep)
        cells = split_cells(self.basis.universe, required)
        scoped = {}
        if not baseline:
            for sites, floor, initial_required, initial_forbidden in self.scoped:
                if initial_required <= must and initial_forbidden <= ban:
                    scoped[sites] = max(scoped.get(sites, 0), floor)
        previous = self.basis.floor(required, ban, deep, strengthen=self.repeat)['lower']
        slates = self.slates[:1] if baseline else self.slates
        weighted = [slate.price(required, ban, cells, prices, scoped, deep, not baseline, detail)
                    for slate in slates]
        lower = max(previous, *(measure['lower'] for measure in weighted))
        return dict(lower=lower, disjoint=previous, weighted=weighted) if detail else lower


def contradictory(required, forbidden):
    return bool(required & forbidden or any(conflict(a, b) for a, b in combinations(required, 2)))


def scope_sets(data):
    return tuple(frozenset(int(mask, 16) for mask in data[key]) for key in ('required', 'forbidden'))


def strengthen_marked_cases(pricing, must, ban, price, checkers, work):
    basis = pricing.basis
    required = tuple(sorted(must))
    cells = split_cells(basis.universe, required)
    alternatives = {}
    for index, checker in checkers.items():
        anchor = basis.blocks[index]
        graph = checker.certificate(must, ban, work)
        metric = None
        try:
            metric = strengthen_block(anchor, required, ban, cells, work,
                                      cover_work=4000, chart_work=2500, metric=True, shell_portfolio=True)
        except ReplayLimit:
            pass
        alternatives[index] = graph, metric
    for slate in price['weighted']:
        total = Fraction(slate['rational'])
        for term in slate['terms']:
            if not (marked := term['marker']):
                continue
            graph, metric = alternatives[marked['anchor']]
            anchor = max(marked['anchor_value'], graph['floor'], metric['floor'] if metric else 0)
            replacement = max(term['lower'], anchor + marked['marker_value'])
            total += Fraction(term['coefficient']) * (replacement - term['lower'])
            term.update(lower=replacement, marker_cases=dict(lower=anchor, graph=graph, metric=metric))
        slate.update(rational=str(total), lower=max(slate['lower'], ceil_fraction(total)))
        price['lower'] = max(price['lower'], slate['lower'])


def split_cases(pricing, target, must, ban, sites, *, marker_work=0):
    """Price both outcomes of each selected original binary column."""
    from near_floor_signatures import ExactFloorChecker

    masks = tuple(pricing.palette.binary[site] for site in sites)
    if len(set(masks)) != len(masks):
        raise ValueError('case sites must identify distinct binary cuts')
    basis = pricing.basis
    if any(not 1 < mask.bit_count() < basis.full.bit_count() for mask in masks):
        raise ValueError('case site must identify a nontrivial binary cut')
    cases = []
    work = Work(marker_work)
    checkers = {}
    if marker_work:
        for slate in pricing.slates:
            for row in slate.rows:
                if row['method'] == 'markers' and row['anchor'] not in checkers:
                    index = row['anchor']
                    checker = ExactFloorChecker(basis.blocks[index], basis.universe,
                                                catalog_work=min(work.left, 2_000_000))
                    checkers[index] = checker
                    work.take(checker.work)
    for choices in product((False, True), repeat=len(sites)):
        required = must | {mask for mask, present in zip(masks, choices, strict=True) if present}
        forbidden = ban | {mask for mask, present in zip(masks, choices, strict=True) if not present}
        row = dict(present=list(choices), scope=scope(required, forbidden),
                   price=pricing.price(required, forbidden, True, detail=True))
        if checkers and not contradictory(required, forbidden):
            strengthen_marked_cases(pricing, required, forbidden, row['price'], checkers, work)
        for slate in row['price'].get('weighted', ()):
            for term in slate['terms']:
                coefficient = Fraction(term['coefficient'])
                if term['marker'] is not None and coefficient:
                    elsewhere = Fraction(slate['rational']) - coefficient * term['lower']
                    capacity = (target - elsewhere) / coefficient
                    term['marker']['anchor_budget'] = capacity // 1 - term['marker']['marker_value']
        cases.append(row)
    return dict(sites=list(sites), splits=list(map(hex, masks)), scope=scope(must, ban),
                conditional_lower=min(case['price']['lower'] for case in cases),
                marker_work=marker_work - work.left, cases=cases)


def decisive_split(pricing, result, deep, baseline):
    target = result['target']
    for row in result['rounds']:
        for case in row['branches']:
            if min(case['present'], case['omitted']) <= target:
                continue
            cut = int(case['split'], 16)
            must, ban = scope_sets(row['parent'])
            prices = dict(present=pricing.price(must | {cut}, ban, deep, baseline=baseline, detail=True),
                          omitted=pricing.price(must, ban | {cut}, deep, baseline=baseline, detail=True))
            return dict(split=case['split'], scope=row['parent'], proof=case, prices=prices)
    return None


STAGES = ('baseline', 'baseline-palette', 'signatures', 'shallow', 'palette')


def evaluate_cutoff(pricing, target, stages, *, blocks, rounds, checks, catalog_work, signature_work,
                    case_sites=(), marker_work=0):
    basis = pricing.basis
    if not 0 <= target < basis.upper or min(rounds, checks, catalog_work, signature_work, marker_work) < 0:
        raise ValueError('invalid cutoff or allowance')
    if not stages or any(stage not in STAGES for stage in stages):
        raise ValueError('unknown cutoff stage or empty stage sequence')
    if any(not 0 <= index < len(basis.blocks) for index in blocks):
        raise ValueError('unknown original block')
    if len(case_sites) > 4 or any(site not in pricing.palette.binary for site in case_sites):
        raise ValueError('at most four original binary case sites are supported')
    required = forbidden = frozenset()
    lower = max(slate.verified['lower'] for slate in pricing.slates)
    ledger = []
    decisive = None
    for stage in stages:
        if lower > target:
            break
        if stage == 'signatures':
            rows = [pricing.certify_group(index, required, forbidden, catalog_work, signature_work)
                    for index in blocks]
            priced = pricing.price(required, forbidden, detail=True)
            lower = max(lower, min(priced['lower'], target + 1))
            ledger.append(dict(stage=stage, scope=scope(required, forbidden), groups=rows, price=priced))
            continue
        deep = stage in ('baseline-palette', 'palette')
        baseline = stage.startswith('baseline')

        def evaluate(must, ban):
            return pricing.price(must, ban, deep, baseline=baseline)

        proof = record(basis, evaluate, target, required, forbidden, basis.candidates,
                       rounds=rounds, checks=checks)
        result = proof['result']
        lower = max(lower, result['lower'])
        ledger.append(dict(stage=stage, proof=proof))
        decisive = decisive_split(pricing, result, deep, baseline) or decisive
        required, forbidden = scope_sets(result['final'])
    case_log = None
    if case_sites and lower <= target:
        case_log = split_cases(pricing, target, required, forbidden, case_sites, marker_work=marker_work)
        lower = max(lower, min(case_log['conditional_lower'], target + 1))
    return dict(kind='weighted_cutoff_v1', target=target, upper=basis.upper, lower=lower,
                status='closed' if lower > target else 'open', stages=ledger, final_scope=scope(required, forbidden),
                decisive=decisive, fork=case_log, palette_work=pricing.palette.used, palette_caps=pricing.palette.capped)


def read(path):
    return json.loads(Path(path).read_bytes())


def make_proof(inputs, limits):
    for entry in (*inputs['original'].values(), inputs['partition'], *inputs['weighted']):
        if pin(entry['path']) != entry:
            raise ValueError('a pinned cutoff input has changed')
    original = inputs['original']
    basis = load_near_cutoff(*(original[key]['path'] for key in ('receipt', 'source', 'source_splits')))
    basis = replay_partition(basis, read(inputs['partition']['path']))
    pricing = CutoffPricing(basis, [read(entry['path']) for entry in inputs['weighted']], limits['palette_work'])
    proof_limits = {key: value for key, value in limits.items() if key != 'palette_work'}
    result = evaluate_cutoff(pricing, **proof_limits)
    return dict(inputs=inputs, limits=limits, **result)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--receipt', type=Path)
    parser.add_argument('--source', type=Path)
    parser.add_argument('--source-splits', type=Path)
    parser.add_argument('--partition', type=Path)
    parser.add_argument('--weighted', type=Path, action='append')
    parser.add_argument('--target', type=int)
    parser.add_argument('--stage', action='append', choices=STAGES)
    parser.add_argument('--exact-block', type=int, action='append', default=[])
    parser.add_argument('--case-site', type=int, action='append', default=[])
    parser.add_argument('--rounds', type=int, default=4)
    parser.add_argument('--checks', type=int, default=1800)
    parser.add_argument('--palette-work', type=int, default=100_000_000)
    parser.add_argument('--catalog-work', type=int, default=5_000_000)
    parser.add_argument('--signature-work', type=int, default=30_000_000)
    parser.add_argument('--marker-work', type=int, default=0)
    parser.add_argument('--output', type=Path)
    parser.add_argument('--verify', type=Path)
    args = parser.parse_args()
    if args.verify:
        old = read(args.verify)
        report = make_proof(old['inputs'], old['limits'])
        if json.loads(json.dumps(report)) != old:
            raise ValueError('cold weighted cutoff differs from the saved proof')
    else:
        if not all((args.receipt, args.source, args.source_splits, args.partition, args.weighted)) or args.target is None:
            parser.error('provide all original input paths, weighted proofs and target cutoff')
        inputs = dict(original={key: pin(getattr(args, key)) for key in ('receipt', 'source', 'source_splits')},
                      partition=pin(args.partition), weighted=[pin(path) for path in args.weighted])
        limits = dict(target=args.target, stages=args.stage or ['shallow', 'signatures', 'palette'],
                      blocks=args.exact_block, rounds=args.rounds, checks=args.checks, case_sites=args.case_site,
                      palette_work=args.palette_work, catalog_work=args.catalog_work,
                      signature_work=args.signature_work, marker_work=args.marker_work)
        report = make_proof(inputs, limits)
    if args.output:
        args.output.write_text(json.dumps(report, indent=2) + '\n')
    print(json.dumps({key: report[key] for key in ('status', 'lower', 'upper')}, sort_keys=True))


if __name__ == '__main__':
    main()
