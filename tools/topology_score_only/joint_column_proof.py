"""Exact original-column packing, dual and optimal-face certificates."""

import argparse
from collections import defaultdict
from collections.abc import Mapping, Sequence
from dataclasses import dataclass
from fractions import Fraction
import json
from math import lcm
from pathlib import Path

from weighted_column_proof import ceil_fraction


@dataclass(frozen=True)
class ColumnInequality:
    """A certified lower bound on a sum of original-column excess costs."""

    coefficients: tuple[tuple[int, int | Fraction], ...]
    excess: int | Fraction


@dataclass(frozen=True)
class PackingReplay:
    rational_lower: Fraction
    rational_dual: Fraction | None
    loads: Mapping[int, Fraction]

    @property
    def lower(self) -> int:
        return ceil_fraction(self.rational_lower)

    @property
    def proves_optimum(self) -> bool:
        return self.rational_lower == self.rational_dual


@dataclass(frozen=True)
class Congruence:
    modulus: int
    multipliers: Mapping[int, int]


@dataclass(frozen=True)
class ParityReplay:
    excluded_score: int
    active_terms: int
    live_sites: int
    remainder: int

    @property
    def lower(self) -> int:
        return self.excluded_score + 1


def _rational(value):
    return type(value) in (int, Fraction)


def _validate_singletons(singleton_floors):
    if any(type(site) is not int or site < 1 or type(floor) is not int or floor < 0
           for site, floor in singleton_floors.items()):
        raise ValueError('invalid original coordinate or singleton floor')


def _validate_row(row, singleton_floors=None):
    if not isinstance(row, ColumnInequality) or not _rational(row.excess) or row.excess < 0:
        raise ValueError('invalid original-column lower bound')
    seen = set()
    for site, coefficient in row.coefficients:
        if (type(site) is not int or site < 1 or site in seen
                or not _rational(coefficient) or coefficient <= 0
                or (singleton_floors is not None and site not in singleton_floors)):
            raise ValueError('invalid coordinate or coefficient in original-column inequality')
        seen.add(site)
    if not seen:
        raise ValueError('empty original-column inequality')


def column_bound(sites, absolute_lower, singleton_floors):
    """Convert an absolute lower bound into a unit-coefficient excess row."""
    sites = tuple(sites)
    if type(absolute_lower) is not int or absolute_lower < 0:
        raise ValueError('invalid absolute column-group lower bound')
    if any(site not in singleton_floors for site in sites):
        raise ValueError('column group lies outside the original coordinates')
    floor = absolute_lower - sum(singleton_floors[site] for site in sites)
    row = ColumnInequality(tuple((site, 1) for site in sites), max(0, floor))
    _validate_row(row, singleton_floors)
    return row


def _combine_blocks(blocks, scales, surplus):
    coefficients = []
    excess = Fraction(surplus)
    for index, scale in scales:
        if type(index) is not int or not 0 <= index < len(blocks):
            raise ValueError('surplus block outside its pinned partition')
        block = blocks[index]
        _validate_row(block)
        if any(coefficient != 1 for _, coefficient in block.coefficients):
            raise ValueError('intrinsic block row requires unit coefficients')
        coefficients.extend((site, scale) for site, _ in block.coefficients)
        excess += scale * block.excess
    row = ColumnInequality(tuple(sorted(coefficients)), excess)
    _validate_row(row)
    return row


def surplus_sum_bound(blocks: Sequence[ColumnInequality], indices, minimum_extra):
    """Price a verified rank or cover debit over disjoint original blocks."""
    if type(minimum_extra) is not int or minimum_extra < 0:
        raise ValueError('invalid block surplus bound')
    return _combine_blocks(blocks, ((index, 1) for index in indices), minimum_extra)


def threshold_disjunction_bound(blocks: Sequence[ColumnInequality], alternatives):
    """Convert a verified disjunction of absolute block surpluses to a row."""
    alternatives = tuple(alternatives)
    if any(type(threshold) is not int or threshold < 1 for _, threshold in alternatives):
        raise ValueError('block threshold must be a positive integer')
    # Each nonnegative surplus divided by its threshold contributes a
    # nonnegative amount. One satisfied alternative contributes at least one.
    return _combine_blocks(blocks, ((index, Fraction(1, threshold))
                                     for index, threshold in alternatives), 1)


def _validate_portfolio(singleton_floors, inequalities):
    _validate_singletons(singleton_floors)
    for index, row in inequalities.items():
        if type(index) is not int or index < 0:
            raise ValueError('invalid original-column inequality index')
        _validate_row(row, singleton_floors)


def _packing_total(singleton_total, inequalities, allocation, verify_term):
    loads = defaultdict(Fraction)
    total = Fraction(singleton_total)
    for index, weight in allocation.items():
        if type(index) is not int or index not in inequalities or not _rational(weight) or weight <= 0:
            raise ValueError('expected a positive exact weight on a known inequality')
        row = inequalities[index]
        for site, slope in row.coefficients:
            loads[site] += weight * slope
            if loads[site] > 1:
                raise ValueError('overallocated original coordinate')
        total += weight * row.excess
        if verify_term is not None:
            verify_term(index)
    return total, dict(loads)


def replay_packing(singleton_floors, inequalities, allocation, dual=None, *, verify_term=None):
    """Check a packing of certified rows and an optional exact portfolio dual.

    ``verify_term(index)`` may reconstruct each positively weighted row from
    pinned observations. It raises on failed provenance or numerical replay.
    The dual supplies one nonnegative price per original coordinate and must
    cover every row in the frozen portfolio.
    """
    _validate_portfolio(singleton_floors, inequalities)
    singleton_total = sum(singleton_floors.values())
    lower, loads = _packing_total(singleton_total, inequalities, allocation, verify_term)
    upper = None
    if dual is not None:
        if any(type(site) is not int or site not in singleton_floors or not _rational(price) or price < 0
               for site, price in dual.items()):
            raise ValueError('invalid original-coordinate dual price')
        for row in inequalities.values():
            if sum(dual.get(site, 0) * slope for site, slope in row.coefficients) < row.excess:
                raise ValueError('dual prices do not cover the frozen portfolio')
        upper = Fraction(singleton_total) + sum(dual.values(), Fraction())
        if upper < lower:
            raise ValueError('dual objective falls below the feasible packing')
    return PackingReplay(lower, upper, loads)


def replay_parity(singleton_floors, inequalities, allocations, congruence, *, verify_term=None):
    """Exclude an integral score using several same-score proof packings.

    At their common score each positive row is tight, and each original site
    with spare capacity in any packing has zero excess. After eliminating
    these zero sites, the recorded combination of tight equations must have
    coefficients divisible by the modulus and a nondivisible right-hand side.
    """
    _validate_portfolio(singleton_floors, inequalities)
    if (type(congruence.modulus) is not int or congruence.modulus < 2 or not congruence.multipliers
            or any(type(index) is not int or type(value) is not int or value == 0
                   for index, value in congruence.multipliers.items())):
        raise ValueError('invalid congruence modulus or row multipliers')
    needed = set()
    live = set(singleton_floors)
    excluded = None
    singleton_total = sum(singleton_floors.values())
    for allocation in allocations:
        total, loads = _packing_total(singleton_total, inequalities, allocation, None)
        if total.denominator != 1 or (excluded is not None and total != excluded):
            raise ValueError('parity packings must give the same integral score')
        excluded = int(total)
        needed.update(allocation)
        live.intersection_update(site for site, weight in loads.items() if weight == 1)
    if excluded is None or not congruence.multipliers.keys() <= needed:
        raise ValueError('congruence uses a row without an established tight equality')
    lhs = defaultdict(int)
    rhs = 0
    for index, multiplier in congruence.multipliers.items():
        row = inequalities[index]
        scale = lcm(Fraction(row.excess).denominator,
                    *(Fraction(slope).denominator for _, slope in row.coefficients))
        for site, slope in row.coefficients:
            if site in live:
                lhs[site] += multiplier * int(scale * slope)
        rhs += multiplier * int(scale * row.excess)
    remainder = rhs % congruence.modulus
    if not remainder or any(value % congruence.modulus for value in lhs.values()):
        raise ValueError('congruence does not contradict integral original-column excess')
    if verify_term is not None:
        for index in sorted(needed):
            verify_term(index)
    return ParityReplay(excluded, len(needed), len(live), remainder)


def joint_portfolio(archive, panel, weighted, *, component_work=20_000, group_work=80_000_000):
    """Rebuild the indexed finite portfolio and a verifier for its selected rows."""
    from block_surplus import canonical, minimum_surplus
    from forced_block_bounds import Work
    from structural_surplus_proof import NetworkClaims, replay_ranks
    from weighted_column_proof import _Study, _group

    basis, floors = archive.basis, archive.floors
    if panel['observation_pins'] != basis.pins or weighted['inputs'] != basis.pins:
        raise ValueError('joint proof stages use different original observations or Sources')
    if (panel['upper'] != basis.upper or weighted['upper'] != basis.upper
            or panel['exact_floor_sum'] != sum(floors)):
        raise ValueError('joint proof stages use different attained or intrinsic scores')
    singletons = {site: len(parts) - 1 for site, parts in basis.columns.items()}
    if weighted['singleton_floor'] != sum(singletons.values()):
        raise ValueError('weighted portfolio uses a different singleton floor')
    blocks = [column_bound(block.coordinates, floor, singletons)
              for block, floor in zip(basis.blocks, floors, strict=True)]
    if sorted(site for block in blocks for site, _ in block.coefficients) != sorted(singletons):
        raise ValueError('joint proof requires a disjoint partition of the original active coordinates')

    archived_clauses = set(archive.split_clauses)
    network_clauses = {}
    for row in panel['network_evidence']:
        (clause,) = canonical([row['terms']], len(blocks))
        network_clauses[clause] = row
    clauses = canonical((*archived_clauses, *network_clauses), len(blocks))
    network = NetworkClaims(archive, panel)
    study = _Study(basis, Work(group_work), weighted['group_work'])
    rows = {}
    claims = {}
    row_indices = {}

    def add(row, claim):
        if not row.excess:
            return
        key = tuple(sorted(row.coefficients))
        if key not in row_indices:
            row_indices[key] = len(rows)
        index = row_indices[key]
        if index not in rows or row.excess > rows[index].excess:
            rows[index] = ColumnInequality(key, row.excess)
            claims[index] = claim

    for index, row in enumerate(blocks):
        add(row, ('intrinsic', index))
    for row in weighted['portfolio']:
        group = _group(row)
        add(column_bound(group.sites, group.lower, singletons), ('weighted', row))
    for clause in clauses:
        family = 'archived_clause' if clause in archived_clauses else 'network_clause'
        add(threshold_disjunction_bound(blocks, clause), (family, clause))
    for row in panel['ranks']:
        a, b = row['blocks']
        rank = row['rank']
        if type(rank) is not int or rank < 1:
            raise ValueError('invalid original-block pair rank')
        add(surplus_sum_bound(blocks, (a, b), rank), ('rank', a, b, rank))

    parent = list(range(len(blocks)))

    def find(index):
        while parent[index] != index:
            parent[index] = parent[parent[index]]
            index = parent[index]
        return index

    for clause in clauses:
        first = find(clause[0][0])
        for index, _ in clause[1:]:
            parent[find(index)] = first
    components = defaultdict(list)
    for clause in clauses:
        components[find(clause[0][0])].append(clause)
    for component in components.values():
        indices = sorted({index for clause in component for index, _ in clause})
        local = {index: i for i, index in enumerate(indices)}
        bound = minimum_surplus([blocks[index].excess for index in indices],
                                [tuple((local[i], a) for i, a in row) for row in component],
                                work_limit=component_work)
        add(surplus_sum_bound(blocks, indices, bound['extra']), ('component', indices, bound['lower']))

    checked_network = set()

    def verify_clause(clause):
        if clause not in archived_clauses and clause not in checked_network:
            network.verify(network_clauses[clause])
            checked_network.add(clause)

    checked = set()

    def verify_term(index):
        if index in checked:
            return
        family, *args = claims[index]
        if family == 'weighted':
            study.verify(_group(args[0]))
        elif family in ('archived_clause', 'network_clause'):
            verify_clause(args[0])
        elif family == 'component':
            for clause in components[find(args[0][0])]:
                verify_clause(clause)
        elif family == 'rank':
            a, b, rank = args
            replay_ranks(basis, [{'blocks': [a, b], 'rank': rank}])
        checked.add(index)

    return singletons, rows, claims, verify_term


def _read_pinned(record):
    from near_cutoff import pin

    path = Path(record['path'])
    if pin(path) != record:
        raise ValueError(f'pinned proof input changed: {path}')
    return path, json.loads(path.read_bytes())


def replay_receipt(receipt_path, parity_path=None, *, connectors_path=None):
    """Replay a saved joint packing with the exact archived proof inputs it pins."""
    from near_cutoff import pin
    from structural_surplus_proof import load_archive

    receipt = json.loads(receipt_path.read_bytes())
    inputs = receipt['inputs']
    partition_path, _ = _read_pinned(inputs['archived']['partition'])
    surplus_path, surplus = _read_pinned(inputs['archived']['surplus'])
    if connectors_path is None and not surplus.get('exact_block_gains'):
        connector_pin = inputs['archived'].get('connectors', surplus.get('connectors'))
        if connector_pin is not None:
            connectors_path, _ = _read_pinned(connector_pin)
    archive = load_archive(partition_path, surplus_path, connectors_path)
    if archive.basis.pins != inputs['observations'] or archive.basis.upper != receipt['upper']:
        raise ValueError('joint receipt uses a different observation or attainment basis')
    _, panel = _read_pinned(inputs['network_and_rank'])
    _, weighted = _read_pinned(inputs['weighted'])
    # Older machine receipts use this bounded per-component allowance.
    component_work = receipt.get('component_work', 20_000)
    singletons, rows, claims, verify_term = joint_portfolio(archive, panel, weighted, component_work=component_work)
    if len(rows) != receipt['terms'] or sum(singletons.values()) != receipt['singleton_base']:
        raise ValueError('reconstructed original-column portfolio differs from the saved model')
    active = {}
    for entry in receipt['allocations']:
        index = entry['index']
        if (type(index) is not int or index in active or index not in rows
                or json.loads(json.dumps(claims[index])) != entry['rule']
                or rows[index].excess != Fraction(entry['excess'])):
            raise ValueError('saved positive term differs from its reconstructed inequality')
        active[index] = Fraction(entry['weight'])
    dual = {int(site): Fraction(weight) for site, weight in receipt['dual'].items()}
    packing = replay_packing(singletons, rows, active, dual, verify_term=verify_term)
    if (packing.rational_lower != Fraction(receipt['rational_floor'])
            or packing.rational_dual != Fraction(receipt['rational_portfolio_upper'])
            or packing.proves_optimum != receipt['proved_lp_optimum']
            or max(packing.loads.values(), default=0) != Fraction(receipt['max_site_load'])):
        raise ValueError('reconstructed joint packing differs from the saved result')
    result = dict(rational_floor=str(packing.rational_lower), rational_portfolio_upper=str(packing.rational_dual),
                  proved_lp_optimum=packing.proves_optimum, lower=packing.lower, upper=archive.basis.upper)
    if parity_path is not None:
        parity = json.loads(parity_path.read_bytes())
        if parity['lp_certificate'] != pin(receipt_path):
            raise ValueError('parity proof refers to a different joint packing')
        banks = [{int(index): Fraction(weight) for index, weight in bank.items()} for bank in parity['banks']]
        contradiction = parity['contradiction']
        weights = dict(contradiction['weights'])
        if len(weights) != len(contradiction['weights']):
            raise ValueError('parity proof repeats an equality index')
        congruence = Congruence(contradiction['prime'], weights)
        checked = replay_parity(singletons, rows, [active, *banks], congruence, verify_term=verify_term)
        if checked.lower != parity['lower'] or checked.remainder != contradiction['rhs']:
            raise ValueError('reconstructed parity exclusion differs from the saved result')
        result.update(lower=checked.lower, excluded_score=checked.excluded_score,
                      active_terms=checked.active_terms, live_sites=checked.live_sites)
    if result['lower'] > result['upper']:
        raise ValueError('joint proof contradicts the checked attainment')
    return result


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('receipt', type=Path)
    parser.add_argument('--parity', type=Path)
    parser.add_argument('--connectors', type=Path,
                        help='optional pinned connector-strengthening receipt for an archived partition')
    args = parser.parse_args()
    try:
        result = replay_receipt(args.receipt, args.parity, connectors_path=args.connectors)
    except (ValueError, KeyError, TypeError, OSError) as exc:
        parser.exit(2, f'INVALID {exc}\n')
    print(json.dumps(result, sort_keys=True))


if __name__ == '__main__':
    main()
