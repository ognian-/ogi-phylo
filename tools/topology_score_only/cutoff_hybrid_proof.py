"""Replay selected original-column hybrid terms under fresh split cutoffs."""

import argparse
from collections import Counter, defaultdict
from dataclasses import dataclass
from fractions import Fraction
from functools import lru_cache
from itertools import product
import json
from math import lcm
from pathlib import Path
import time

from cutoff_column_proof import PalettePricing
from forced_block_bounds import Work
from genome_repeat_bound import RepeatedGenomeFloors
from joint_column_proof import ColumnInequality, replay_packing
from near_cutoff import Block, load_near_cutoff, pin, split_cells
from partition_search import replay_partition
from split_frontier import record, replay, scope as split_scope
from split_proof import conflict
from weighted_column_proof import _Study, _group, replay_weighted_columns


def open_pinned(entry):
    path = Path(entry['path'])
    if pin(path) != entry:
        raise ValueError(f'input pin changed for {path.name}')
    return json.loads(path.read_bytes())


def inconsistent(required, forbidden):
    return bool(set(required) & forbidden or any(conflict(a, b) for i, a in enumerate(required) for b in required[:i]))


def allowed(mask, present, required, forbidden):
    return (mask not in forbidden and all(not conflict(mask, s) for s in required)) if present else mask not in required


@dataclass(frozen=True)
class Term:
    name: str
    support: tuple
    absolute: Fraction
    weight: Fraction
    kind: str
    pieces: tuple
    split: int = 0
    markers: tuple = ()


class Groups:
    def __init__(self, incumbent, study):
        self.basis = incumbent
        self.study = study
        self.blocks = []
        self.ids = {}
        self.owners = []
        for block in incumbent.blocks:
            self.owners.append(self.add(block.coordinates, block.lower, block.bridges))

    def add(self, sites, lower, bridges=()):
        sites = tuple(sites)
        key = sites, lower, tuple(sorted(bridges))
        if key in self.ids:
            return self.ids[key]
        packed = {0: self.basis.universe}
        ref = 0
        binary = []
        for at, site in enumerate(sites):
            states = self.study.domains[site]
            packed = {g | (state << (2 * at)): hit for g, tips in packed.items()
                      for state, group in states if (hit := tips & group)}
            ref |= next(state for state, group in states if group & self.basis.reference_bit) << (2 * at)
            if site in self.study.binary:
                binary.append((site, self.study.binary[site], 3 << (2 * at)))
        index = len(self.blocks)
        self.blocks.append(Block(index, sites, lower, packed, ref, frozenset(bridges), tuple(binary)))
        self.ids[key] = index
        return index


def compile_hybrid(name, receipt, incumbent, groups, study):
    current = open_pinned(receipt['prior_surplus'])
    prior = Path(receipt['archived_replay']['path'])
    if pin(prior) != receipt['archived_replay'] or receipt['previous_inputs'] != incumbent.pins:
        raise ValueError('hybrid original basis changed')
    if receipt['base'] != sum(study.floors.values()) or receipt['upper'] != incumbent.upper:
        raise ValueError('hybrid endpoint identity changed')
    if tuple(current['original_floors']) != tuple(b.lower for b in incumbent.blocks) or current['required'] or current['forbidden']:
        raise ValueError('unconditional independent block floors differ')
    clauses = {tuple(sorted(map(tuple, p['terms']))): p for p in current['proofs']}
    terms = []
    for ordinal, row in enumerate(receipt['terms']):
        kind, payload = row['proof']
        pieces = markers = ()
        split = 0
        weight = Fraction(row['weight'])
        surplus = Fraction(row['floor'])
        if kind == 'weighted':
            group = _group(payload)
            study.verify(group)
            support = tuple((site, Fraction(1)) for site in group.sites)
            absolute = Fraction(group.lower)
            slot = groups.add(group.sites, group.lower)
            pieces = ((slot, 1),)
            if group.method == 'markers':
                kind = 'marker'
                markers = tuple((site, study.binary[site]) for site in group.markers)
                pieces += ((groups.owners[group.anchor], 1),)
        elif kind == 'intrinsic':
            block = incumbent.blocks[payload]
            support = tuple((site, Fraction(1)) for site in block.coordinates)
            absolute = Fraction(block.lower)
            pieces = ((groups.owners[payload], 1),)
        elif kind == 'disjunction':
            clause = clauses[tuple(sorted(map(tuple, payload)))]
            ((a, x), (b, y)) = clause['terms']
            split = int(clause['left'], 16)
            if clause['rule'] != 'opposite' or split != int(clause['right'], 16):
                raise ValueError('conditional replay supports opposite-split disjunctions')
            for block_index, threshold, present in ((a, x, False), (b, y, True)):
                required = (split,) if present else ()
                forbidden = frozenset() if present else frozenset((split,))
                block = incumbent.blocks[block_index]
                if incumbent._bound_block(block, required, forbidden, split_cells(incumbent.universe, required), True)[0] < block.lower + threshold:
                    raise ValueError('original hybrid clause does not survive replay')
            support = tuple((site, Fraction(1, count)) for index, count in ((a, x), (b, y))
                            for site in incumbent.blocks[index].coordinates)
            absolute = 1 + Fraction(incumbent.blocks[a].lower, x) + Fraction(incumbent.blocks[b].lower, y)
            pieces = ((groups.owners[a], x), (groups.owners[b], y))
            if x == y:
                sites = tuple(sorted(site for site, _ in support))
                pieces += ((groups.add(sites, int(absolute * x)), x),)
        else:
            raise ValueError(f'unsupported selected hybrid term {kind}')
        if absolute - sum(degree * study.floors[site] for site, degree in support) != surplus:
            raise ValueError('hybrid selected group floor differs on replay')
        terms.append(Term(f'{name}:{ordinal}', support, absolute, weight, kind, pieces, split, markers))
    ledger = Ledger(name, terms, study.floors)
    if ledger.exact != Fraction(receipt['exact']) or max(receipt['prior'], ledger.lower) != receipt['lower']:
        raise ValueError('independent selected term sum differs from hybrid receipt')
    return ledger


class Ledger:
    def __init__(self, name, terms, floors):
        self.name = name
        self.terms = terms
        rows = {}
        allocation = {}
        multiplier = []
        for index, term in enumerate(terms):
            rows[index] = ColumnInequality(term.support, term.absolute - sum(
                capacity * floors[site] for site, capacity in term.support))
            allocation[index] = term.weight
            multiplier.extend(term.weight / count for _, count in term.pieces)
            multiplier.append(term.weight * term.absolute)
        proof = replay_packing(floors, rows, allocation)
        loads = defaultdict(Fraction, proof.loads)
        self.scale = lcm(*(value.denominator for value in multiplier), *(v.denominator for v in loads.values()))
        self.residual = {site: int(self.scale * (1 - loads[site])) for site in floors if loads[site] < 1}
        self.loads = {site: str(value) for site, value in sorted(loads.items())}
        self.start = [int(self.scale * term.weight * term.absolute) for term in terms]
        self.factors = [tuple(int(self.scale * term.weight / count) for _, count in term.pieces) for term in terms]
        self.exact, self.lower = proof.rational_lower, proof.lower

    def summary(self):
        return dict(lower=self.lower, exact=str(self.exact), scale=self.scale, original_site_loads=self.loads,
                    term_families=dict(Counter(term.kind for term in self.terms)), terms=len(self.terms))


class Price:
    def __init__(self, incumbent, groups, ledgers, limit, starting):
        self.basis = incumbent
        self.groups = groups.blocks
        self.ledgers = ledgers
        self.base_repeat = RepeatedGenomeFloors(incumbent.blocks)
        self.repeated = RepeatedGenomeFloors(self.groups)
        self.starting = starting
        self.binary = groups.study.binary
        self.site_pricing = PalettePricing(incumbent, limit)
        self.ledgers_queries = Counter()

    def evaluate(self, required, forbidden, deep, floors=False):
        required, forbidden = tuple(sorted(required)), frozenset(forbidden)
        if inconsistent(required, forbidden):
            impossible = self.basis.upper + 1
            if floors:
                return dict(value=impossible, ledgers={}, intrinsic_partition=impossible,
                            raised_terms={}, already_decided=[], cells=0, contradiction=True)
            return impossible
        palette = self.site_pricing.palette(required) if deep else None

        @lru_cache(maxsize=None)
        def context(fixed, banned):
            return self.site_pricing.apply(fixed, banned, palette), split_cells(self.basis.universe, fixed)

        @lru_cache(maxsize=None)
        def group(index, fixed, banned, direct):
            row = self.groups[index]
            sites, cells = context(fixed, banned)
            value = max(self.repeated(row, fixed, banned, cells), sum(sites[s] for s in row.coordinates))
            if direct and len(row.coordinates) <= 32:
                value = max(value, self.basis._bound_block(row, fixed, banned, cells, False)[0])
            return value

        def fork(mask, present, fixed, banned):
            return ((tuple(sorted({*fixed, mask})), banned) if present else (fixed, banned | {mask}))

        sites, cells = context(required, forbidden)
        values = {}
        upgrades = {}
        for ledger in self.ledgers:
            total = sum(value * sites[site] for site, value in ledger.residual.items())
            changes = []
            for term, initial, factors in zip(ledger.terms, ledger.start, ledger.factors, strict=True):
                pieces = term.pieces
                if term.kind == 'disjunction':
                    alternatives = []
                    for present in (False, True):
                        if not allowed(term.split, present, required, forbidden):
                            continue
                        fixed, banned = fork(term.split, present, required, forbidden)
                        score = 0
                        for k, (slot, threshold) in enumerate(pieces[:2]):
                            price = group(slot, fixed, banned, True)
                            if k == int(present):
                                price = max(price, self.groups[slot].lower + threshold)
                            score += factors[k] * price
                        alternatives.append(score)
                    value = min(alternatives)
                    if len(pieces) > 2:
                        value = max(value, factors[2] * group(pieces[2][0], required, forbidden, False))
                else:
                    value = group(pieces[0][0], required, forbidden, term.kind != 'frozen')
                    if term.kind == 'marker':
                        masks = sorted({mask for _, mask in term.markers})
                        alternatives = []
                        for orders in product((False, True), repeat=len(masks)):
                            if not all(allowed(mask, present, required, forbidden) for mask, present in zip(masks, orders, strict=True)):
                                continue
                            fixed, banned = required, forbidden
                            for mask, present in zip(masks, orders, strict=True):
                                fixed, banned = fork(mask, present, fixed, banned)
                            if inconsistent(fixed, banned):
                                continue
                            marker_sites = context(fixed, banned)[0]
                            alternatives.append(group(pieces[1][0], fixed, banned, True) +
                                                sum(marker_sites[site] for site, _ in term.markers))
                        value = max(value, min(alternatives))
                    value *= factors[0]
                total += max(initial, value)
                if floors and value > initial:
                    changes.append((term.name, str(Fraction(value - initial, ledger.scale))))
            values[ledger.name] = -(-total // ledger.scale)
            upgrades[ledger.name] = changes
        previous = self.basis.floor(required, forbidden, False, strengthen=self.base_repeat)['lower']
        selected = max([self.starting, previous, *values.values()])
        if floors:
            return dict(value=selected, ledgers=values, intrinsic_partition=previous, raised_terms=upgrades,
                        already_decided=[ledger.name for ledger in self.ledgers
                                         if any(t.split and (t.split in required or t.split in forbidden)
                                                for t in ledger.terms)], cells=len(cells))
        self.ledgers_queries['calls'] += 1
        for name, value in values.items():
            self.ledgers_queries[name + '_wins'] += value == selected and value > max(self.starting, previous)
        return selected


def scopes(result):
    def parse(which):
        return frozenset(int(mask, 16) for mask in result['final'][which])
    return parse('required'), parse('forbidden')


def candidate_order(basis, ledgers):
    favored = Counter()
    for ledger in ledgers:
        for term in ledger.terms:
            if term.split:
                favored[term.split] += 4
            for _, mask in term.markers:
                favored[mask] += 1
    pool = set(basis.candidates) | set(favored)
    return tuple(sorted(pool, key=lambda mask: (-favored[mask], mask)))


def load_selected_proofs(frozen_path, archived_path, ranked_path):
    paths = dict(frozen=frozen_path, archived=archived_path, ranked=ranked_path)
    frozen, archive, ranked = (json.loads(path.read_bytes()) for path in paths.values())
    source = archive['previous_inputs']
    basis = load_near_cutoff(*(source[key]['path'] for key in ('receipt', 'source', 'source_splits')), replay_work=300_000_000)
    incumbent = replay_partition(basis, open_pinned(archive['partition']), Work(120_000_000))
    expanded = open_pinned(archive['weighted'])
    if ranked['weighted'] != archive['weighted'] or ranked['partition'] != archive['partition']:
        raise ValueError('selected certificates use distinct observation domains')
    verify_frozen = replay_weighted_columns(basis, incumbent, frozen)
    study = _Study(incumbent, Work(80_000_000), expanded['group_work'])
    groups = Groups(incumbent, study)
    frozen_terms = []
    for i, row in enumerate(frozen['terms']):
        slot = groups.add(tuple(row['sites']), row['lower'])
        frozen_terms.append(Term(f'frozen:{i}', tuple((s, Fraction(1)) for s in row['sites']), Fraction(row['lower']),
                                 Fraction(row['coefficient']), 'frozen', ((slot, 1),)))
    baseline = Ledger('frozen', frozen_terms, study.floors)
    ledgers = [baseline, compile_hybrid('archived', archive, incumbent, groups, study),
               compile_hybrid('ranked', ranked, incumbent, groups, study)]
    if baseline.exact != Fraction(verify_frozen['rational_total']):
        raise ValueError('frozen weights differ from their checked packing')
    return incumbent, groups, ledgers, {name: pin(path) for name, path in paths.items()}


def prove_selected_cutoffs(incumbent, groups, ledgers, inputs, limits, expected=None):
    numerics = ('checks', 'rounds', 'levels', 'palette_work', 'probes')
    if (any(type(limits[key]) is not int or limits[key] < 0 for key in numerics)
            or not limits['levels'] or type(limits['frozen_only']) is not bool):
        raise ValueError('invalid selected cutoff allowance')
    if expected is not None and (expected['inputs'] != inputs or expected['limits'] != limits):
        raise ValueError('cutoff replay uses different selected proofs or limits')
    ordered = candidate_order(incumbent, ledgers)
    starting = max(incumbent.unconditional, *(ledger.lower for ledger in ledgers))
    if starting > incumbent.upper:
        raise ValueError('selected floor exceeds checked Source attainment')
    judge = Price(incumbent, groups, ledgers[:1] if limits['frozen_only'] else ledgers,
                  limits['palette_work'], starting)
    trials = []
    lower = starting
    for target in range(starting, min(starting + limits['levels'], incumbent.upper)):
        fixed = forbidden = frozenset()
        stages = []
        for phase in ('shallow', 'deep'):
            def callback(a, b):
                return judge.evaluate(a, b, phase == 'deep')
            if expected is None:
                receipt = record(incumbent, callback, target, fixed, forbidden, ordered,
                                 rounds=limits['rounds'], checks=limits['checks'])
            else:
                receipt = expected['trials'][len(trials)]['stages'][len(stages)]
                if receipt['candidates'] != list(map(hex, ordered)) or receipt['limits'] != {
                        'rounds': limits['rounds'], 'checks': limits['checks']}:
                    raise ValueError('case ordering changed')
                replay(incumbent, callback, target, fixed, forbidden, receipt)
            stages.append(receipt)
            scope = receipt['result']
            fixed, forbidden = scopes(scope)
            print(target, phase, scope['lower'], 'required', len(fixed), 'forbidden', len(forbidden),
                  'checks', scope['checks'], scope['status'], flush=True)
            if scope['excludes_target']:
                lower = target + 1
                break

        probes = []
        unresolved = [mask for mask in ordered if mask not in fixed and mask not in forbidden
                      and all(not conflict(mask, clade) for clade in fixed)]
        site_support = Counter(judge.binary.values())
        if lower <= target:
            # Recheck unresolved candidates on their current common scope.
            ranked_probes = sorted(unresolved, key=lambda mask: (mask != ordered[0], -site_support[mask], mask))
            ranked_probes = ranked_probes[:limits['probes']]
            for mask in ranked_probes:
                a = judge.evaluate(fixed | {mask}, forbidden, True, floors=True)
                b = judge.evaluate(fixed, forbidden | {mask}, True, floors=True)
                probes.append(dict(split=hex(mask), coordinates=site_support[mask], present=a, omitted=b))
                if min(a['value'], b['value']) > target:
                    lower = target + 1
                    break
        trials.append(dict(target=target, lower=lower, excluded=lower > target, unresolved=len(unresolved), stages=stages,
                           probes=probes, final_scope=judge.evaluate(fixed, forbidden, False, floors=True)))
        if lower <= target:
            break
    result = dict(kind='hybrid_conditional_v1', starting=starting, upper=incumbent.upper, lower=lower, trials=trials,
                  inputs=inputs, receipt_inputs=incumbent.pins, merged_candidates=len(ordered),
                  proof_ledgers=[ledger.summary() for ledger in ledgers], limits=limits,
                  palette_work=judge.site_pricing.used, completed_palettes=judge.site_pricing.completed,
                  capped_palettes=judge.site_pricing.capped, pricing_queries=dict(judge.ledgers_queries))
    if expected is not None:
        # Early research receipts named the benchmark in their version tag.
        legacy = expected['kind'].startswith('hybrid_') and expected['kind'].endswith('_conditional_v1')
        comparable = dict(expected, kind=result['kind']) if legacy else expected
        if json.loads(json.dumps(result)) != comparable:
            raise ValueError('cold hybrid cutoff replay differs')
    return result


def probe_open_cutoff(incumbent, groups, ledgers, replayed, prior_path, limits):
    if not replayed['trials']:
        raise ValueError('reserve requires an open cutoff trial')
    trial = replayed['trials'][-1]
    target = trial['target']
    if trial['excluded'] or target != replayed['lower'] or replayed['limits']['frozen_only']:
        raise ValueError('reserve requires a replayed open selected-ledger case')
    judge = Price(incumbent, groups, ledgers, limits['palette_work'], target)
    fixed, banned = scopes(trial['stages'][-1]['result'])
    initial = judge.evaluate(fixed, banned, True, floors=True)
    lower = target + int(initial['value'] > target)
    support = Counter(judge.binary.values())
    preferred = Counter(int(row['split'], 16) for row in trial['probes'])
    for ledger in ledgers:
        for term in ledger.terms:
            if term.split:
                preferred[term.split] += 4
            for _, mask in term.markers:
                preferred[mask] += 2
    candidates = sorted(set(incumbent.candidates) | set(preferred),
                        key=lambda mask: (-preferred[mask], -support[mask], -mask.bit_count(), mask))
    probes = []
    for mask in candidates:
        if lower > target or len(probes) == limits['probes']:
            break
        if mask in fixed or mask in banned or any(conflict(mask, old) for old in fixed):
            continue
        before = split_scope(fixed, banned)
        present = judge.evaluate(fixed | {mask}, banned, True, floors=True)
        omitted = judge.evaluate(fixed, banned | {mask}, True, floors=True)
        admitted = []
        if omitted['value'] > target:
            fixed |= {mask}
            admitted.append('required')
        if present['value'] > target:
            banned |= {mask}
            admitted.append('forbidden')
        row = dict(mask=hex(mask), site_count=support[mask], previous=before, present=present,
                   omitted=omitted, admitted=admitted)
        if admitted:
            row['joined'] = judge.evaluate(fixed, banned, True, floors=True)
            lower = target + int(row['joined']['value'] > target)
        probes.append(row)
    final = judge.evaluate(fixed, banned, True, floors=True)
    lower = max(lower, target + int(final['value'] > target))
    return dict(prior=pin(prior_path), target=target, lower=lower, upper=incumbent.upper, limits=limits,
                initial=initial, final=final, required=len(fixed), forbidden=len(banned), probes=probes,
                palette_work=judge.site_pricing.used, completed_palettes=judge.site_pricing.completed,
                capped_palettes=judge.site_pricing.capped)


def main():
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument('frozen', type=Path)
    cli.add_argument('archived', type=Path)
    cli.add_argument('ranked', type=Path)
    cli.add_argument('output', type=Path)
    cli.add_argument('--verify', type=Path)
    cli.add_argument('--reserve', type=Path, help='cold-replay this open receipt before late probes at its cutoff')
    cli.add_argument('--checks', type=int, default=1000)
    cli.add_argument('--rounds', type=int, default=2)
    cli.add_argument('--levels', type=int, default=2, choices=(1, 2))
    cli.add_argument('--palette-work', type=int, default=25_000_000)
    cli.add_argument('--probes', type=int, default=12)
    cli.add_argument('--frozen-only', action='store_true')
    options = cli.parse_args()
    if min(options.checks, options.rounds, options.palette_work, options.probes) < 0:
        cli.error('invalid bounded allowance')
    start = time.monotonic()
    arguments = load_selected_proofs(options.frozen, options.archived, options.ranked)
    expected = json.loads(options.verify.read_bytes()) if options.verify else None
    if options.reserve is None:
        limits = {key: getattr(options, key) for key in ('checks', 'rounds', 'levels', 'palette_work', 'probes', 'frozen_only')}
        result = prove_selected_cutoffs(*arguments, limits, expected)
    else:
        prior = json.loads(options.reserve.read_bytes())
        replayed = prove_selected_cutoffs(*arguments, prior['limits'], prior)
        limits = dict(probes=options.probes, palette_work=options.palette_work)
        result = probe_open_cutoff(*arguments[:3], replayed, options.reserve, limits)
        if expected is not None and json.loads(json.dumps(result)) != expected:
            raise ValueError('cold reserve replay differs')
    text = json.dumps(result, indent=2) + '\n'
    options.output.write_text(text)
    print('final', result['lower'], result['upper'], 'palette work', result['palette_work'],
          'seconds', round(time.monotonic() - start, 3))


if __name__ == '__main__':
    main()
