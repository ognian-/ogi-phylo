"""Certified overlapping original-column bounds with exact rational weights."""

import argparse
from collections import Counter, defaultdict
from dataclasses import asdict, dataclass
from fractions import Fraction
from itertools import combinations, product
import json
from pathlib import Path
from shlex import split as split_command
from subprocess import TimeoutExpired, run
from tempfile import TemporaryDirectory
import time

from exact_connectors import (ConnectorTrial, axes_for, contracted_graph,
                              minimum_connectors, observed_components)
from forced_block_bounds import (ReplayLimit, Work, cell_bound, projected_metric_bound,
                                 split_projection, strengthen_block, with_position, without_position)
from near_cutoff import load_near_cutoff, split_cells
from partition_search import replay_partition
from split_proof import conflict


@dataclass(frozen=True)
class WeightedTerm:
    sites: tuple
    lower: int
    coefficient: Fraction


def weighted_floor(columns, terms):
    """Return the unrounded lower on TOTAL by allocating excess site costs."""
    if any(type(site) is not int or site < 1 or type(floor) is not int or floor < 0
           for site, floor in columns.items()):
        raise ValueError('invalid singleton coordinate or floor')
    used = defaultdict(Fraction)
    value = Fraction(sum(columns.values()))
    for term in terms:
        coefficient = term.coefficient
        if type(coefficient) not in (int, Fraction) or coefficient < 0:
            raise ValueError('weight must be an exact nonnegative rational')
        sites = term.sites
        if not sites or len(sites) != len(set(sites)) or any(site not in columns for site in sites):
            raise ValueError('invalid original coordinate domain in weighted term')
        if type(term.lower) is not int or term.lower < 0:
            raise ValueError('invalid integer group floor')
        for site in sites:
            used[site] += coefficient
            if used[site] > 1:
                raise ValueError('overallocated original coordinate')
        value += coefficient * (term.lower - sum(columns[site] for site in sites))
    return value


def ceil_fraction(value):
    return -(-value.numerator // value.denominator)


@dataclass(frozen=True)
class Group:
    sites: tuple
    lower: int
    method: str
    anchor: int = -1
    markers: tuple = ()
    exact: bool = False


def _surplus(group, floors):
    return group.lower - sum(floors[site] for site in group.sites)


def _seed(incumbent, floors):
    return [Group(tuple(sorted(block.coordinates)), block.lower, 'incumbent', anchor=block.index)
            for block in incumbent.blocks if block.lower > sum(floors[site] for site in block.coordinates)]


class _Study:
    def __init__(self, incumbent, work, group_work):
        self.basis = incumbent
        self.work = work
        self.group_work = group_work
        self.floors = {site: len(states) - 1 for site, states in incumbent.columns.items()}
        self.domains = {}
        for block in incumbent.blocks:
            domain = split_projection(block, work)
            if self.domains.keys() & domain.keys():
                raise ValueError('incumbent group repeats an original coordinate')
            self.domains.update(domain)
        if self.domains.keys() != self.floors.keys():
            raise ValueError('incumbent does not account for all original active coordinates')
        self.binary = {}
        for site, groups in self.domains.items():
            if len(groups) != 2:
                continue
            split = next(group for _, group in groups if not group & incumbent.reference_bit)
            if 1 < split.bit_count() < incumbent.full.bit_count():
                self.binary[site] = split

    def project(self, sites):
        projected = {0: self.basis.universe}
        for position, site in enumerate(sites):
            projected = with_position(projected, self.domains[site], position, self.work)
        return set(projected)

    def projection(self, sites):
        sites = tuple(sorted(sites))
        if not 2 <= len(sites) <= 32 or len(sites) != len(set(sites)):
            raise ValueError('invalid projected group domain')
        observed = self.project(sites)
        singleton = sum(self.floors[site] for site in sites)
        lower = max(singleton, len(observed) - 1)
        exact = False
        if self.group_work > self.work.left:
            raise ReplayLimit('projected group allowance')
        local = Work(self.group_work)
        try:
            result = cell_bound(observed, len(sites), local, cover_work=4000, chart_work=2500)
            lower = max(lower, result.lower)
            exact = result.method in ('trivial', 'small_exact', 'observed_connected')
            if not exact and len(sites) <= 5:
                axes = axes_for(observed, len(sites), local)
                groups, owner = observed_components(observed, axes, local)
                variants = 1
                for _, states in axes:
                    variants *= len(states)
                if len(groups) <= 9 and variants * 3 ** len(groups) <= local.left:
                    varying = 0
                    for mask, _ in axes:
                        varying |= mask
                    fixed = min(observed) & ~varying
                    catalog = []
                    local.take(variants)
                    for alleles in product(*(states for _, states in axes)):
                        genome = fixed | sum(alleles)
                        if genome not in observed:
                            catalog.append(genome)
                    if len(catalog) <= 254:
                        chart = ConnectorTrial(len(catalog))
                        edges = contracted_graph(owner, catalog, axes, len(groups), chart, local)
                        connectors = minimum_connectors(edges, len(groups), len(catalog), chart, local)
                        if connectors is None or len(observed) - 1 + connectors < lower:
                            raise ValueError('exact projected graph contradicts its certified bound')
                        lower, exact = len(observed) - 1 + connectors, True
            if not exact and len(sites) > 5:
                metric = projected_metric_bound(observed, len(sites), local, shell_portfolio=True)
                lower = max(lower, metric['lower'])
                exact = metric['method'] in ('two_component_exact', 'three_component_exact')
        except ReplayLimit:
            pass
        finally:
            self.work.take(self.group_work - local.left)
        return Group(sites, lower, 'projection', exact=exact)

    def marker_group(self, anchor, markers):
        block = self.basis.blocks[anchor]
        markers = tuple(sorted(markers))
        if not markers or set(markers) & set(block.coordinates) or len(markers) != len(set(markers)):
            raise ValueError('invalid anchor and crossing-marker domain')
        incidence = Counter(self.binary[site] for site in markers)
        if len(incidence) > 3 or any(self.floors[site] != 1 for site in markers):
            raise ValueError('crossing marker proof requires at most three concrete binary splits')
        splits = tuple(sorted(incidence))
        minimum = None
        for present in product((False, True), repeat=len(splits)):
            required = tuple(s for s, keep in zip(splits, present, strict=True) if keep)
            forbidden = frozenset(s for s, keep in zip(splits, present, strict=True) if not keep)
            self.work.take(1)
            if any(conflict(a, b) for a, b in combinations(required, 2)):
                continue
            cells = split_cells(self.basis.universe, required)
            self.work.take(len(block.projected) * len(cells) + len(block.binary) * (1 + len(required)))
            local = self.basis._bound_block(block, required, forbidden, cells, False)[0]
            # A binary marker has score at least two when its exact split is
            # absent. All marker terms own coordinates external to this block.
            penalty = sum(incidence[s] for s in forbidden)
            if minimum is not None and minimum == block.lower:
                break
            if self.group_work > self.work.left:
                raise ReplayLimit('marker group allowance')
            budget = Work(self.group_work)
            try:
                stronger = strengthen_block(block, required, forbidden, cells, budget,
                                            cover_work=4000, chart_work=2500, metric=True,
                                            shell_portfolio=True)['floor']
                local = max(local, stronger)
            except ReplayLimit:
                pass
            finally:
                self.work.take(self.group_work - budget.left)
            value = local + penalty
            minimum = value if minimum is None else min(minimum, value)
        if minimum is None:
            raise ValueError('no exhaustive marker case was priced')
        return Group(tuple(sorted((*block.coordinates, *markers))), len(markers) + minimum,
                     'markers', anchor=anchor, markers=markers)

    def verify(self, group):
        if group.method == 'incumbent':
            if not 0 <= group.anchor < len(self.basis.blocks):
                raise ValueError('unknown incumbent block')
            owner = self.basis.blocks[group.anchor]
            actual = Group(tuple(sorted(owner.coordinates)), owner.lower, 'incumbent', anchor=group.anchor)
        elif group.method == 'projection':
            actual = self.projection(group.sites)
        elif group.method == 'markers':
            if not 0 <= group.anchor < len(self.basis.blocks):
                raise ValueError('unknown marker anchor')
            actual = self.marker_group(group.anchor, group.markers)
        else:
            raise ValueError('unknown weighted group proof method')
        if actual != group:
            raise ValueError('weighted group proof differs on reconstruction')


def _crossings(study):
    basis = study.basis
    singletons = [b.coordinates[0] for b in basis.blocks if len(b.coordinates) == 1 and b.coordinates[0] in study.binary]
    by_block = {}
    for anchor in basis.blocks:
        if len(anchor.coordinates) == 1:
            continue
        local = {}
        for marker in singletons:
            study.work.take(len(anchor.binary))
            crossed = [site for site, split, _ in anchor.binary if conflict(study.binary[marker], split)]
            if crossed:
                local[marker] = tuple(sorted(crossed))
        if local:
            by_block[anchor.index] = local
    return by_block


def _candidate_groups(study, crossings, *, small_cap, broad_cap, marker_cap, marker_arity):
    by_family = Counter()
    exact_family = Counter()
    improved = Counter()
    seen = {}
    basis = study.basis

    def record(group, family, compared=None):
        by_family[family] += 1
        exact_family[family] += group.exact
        old = seen.get(group.sites)
        if compared is None:
            compared = sum(study.floors[site] for site in group.sites)
        if group.lower > compared and (old is None or group.lower > old.lower):
            seen[group.sites] = group
            improved[family] += 1

    complete = True
    try:
        candidate_masks = []
        for anchor, markers in crossings.items():
            for site, checked in markers.items():
                candidate_masks.append((len(checked), anchor, (site,)))
            strongest = sorted(markers, key=lambda site: (-len(markers[site]), site))[:12]
            for width in range(2, marker_arity + 1):
                for combination in combinations(strongest, width):
                    study.work.take()
                    crossed = {site for marker in combination for site in markers[marker]}
                    candidate_masks.append((len(crossed), anchor, combination))
        for _, anchor, markers in sorted(candidate_masks, key=lambda row: (len(row[2]), -row[0], row[1:]))[:marker_cap]:
            group = study.marker_group(anchor, markers)
            record(group, 'markers', basis.blocks[anchor].lower + len(markers))

        def exact_small_groups():
            groups = {width: set() for width in range(2, 6)}
            for i, markers in crossings.items():
                anchor = basis.blocks[i]
                for marker, crossed in markers.items():
                    for site in crossed:
                        groups[2].add(tuple(sorted((marker, site))))
                    pool = (*crossed[:10], *(site for site in anchor.coordinates if site not in crossed))[:10]
                    for width in range(3, 6):
                        for others in combinations(pool[:9 if width <= 3 else 7], width - 1):
                            study.work.take()
                            if any(site in crossed for site in others):
                                groups[width].add(tuple(sorted((marker, *others))))
            return groups

        modest = exact_small_groups()
        for width, coordinates in modest.items():
            cap = small_cap if width == 2 else max(small_cap // 3, 0)
            for sites in sorted(coordinates)[:cap]:
                record(study.projection(sites), f'width{width}')

        # Alternate whole blocks can give up a coordinate to a small cross
        # term, or import a singleton into the former position. The tuple
        # screen orders proposals only; retained groups are scored afresh.
        alternates = []
        for index, markers in crossings.items():
            block = basis.blocks[index]
            for position, old in enumerate(block.coordinates):
                removed = tuple(site for site in block.coordinates if site != old)
                dropped = without_position(block.projected, position, study.work)
                if len(removed) >= 2:
                    record(study.projection(removed), 'drop')
                for marker in markers:
                    packed = with_position(dropped, study.domains[marker], position, study.work)
                    alternates.append((len(packed) - len(block.projected), index, old, marker))
        for _, index, dropped, marker in sorted(alternates, reverse=True)[:broad_cap]:
            sites = tuple(site for site in basis.blocks[index].coordinates if site != dropped) + (marker,)
            record(study.projection(sites), 'exchange')
    except ReplayLimit:
        complete = False
    return seen, dict(screen_complete=complete, measured=dict(by_family), exact=dict(exact_family), improved=dict(improved))


def _greedy(groups, floors, incumbent):
    baseline = tuple((group, Fraction(1)) for group in incumbent)
    best = baseline
    def score(weighted):
        return sum(_surplus(group, floors) * weight for group, weight in weighted)
    for mode in ('gain', 'density'):
        if mode == 'gain':
            key = lambda group: (_surplus(group, floors), -len(group.sites), group.sites)
        else:
            key = lambda group: (Fraction(_surplus(group, floors), len(group.sites)), group.sites)
        used = set()
        selected = []
        for group in sorted(groups, key=key, reverse=True):
            if not used.intersection(group.sites):
                used.update(group.sites)
                selected.append((group, Fraction(1)))
        if score(selected) > score(best):
            best = tuple(selected)
    return best


def _exact_lp_weights(groups, floors, solver, seconds, *, integral=False):
    by_site = defaultdict(list)
    surplus = [_surplus(group, floors) for group in groups]
    for index, group in enumerate(groups, 1):
        for site in group.sites:
            by_site[site].append(index)
    row_sites = sorted(by_site)
    with TemporaryDirectory(prefix='larch3-weighted-columns-') as name:
        model = Path(name) / 'portfolio.lp'
        answer = Path(name) / 'solution.txt'
        options = 'Binary\n' + '\n'.join(f'x{i}' for i in range(1, len(groups) + 1)) + '\n' if integral else ''
        model.write_text('Maximize\n value:\n' + '\n'.join(f'  + {q} x{i}' for i, q in enumerate(surplus, 1))
                         + '\nSubject To\n' + '\n'.join(f' s{site}: ' + ' + '.join(f'x{i}' for i in by_site[site])
                                                         + ' <= 1' for site in row_sites) + '\n' + options + 'End\n')
        try:
            process = run([*solver, '--lp', str(model), '--write', str(answer), '--tmlim', str(seconds)],
                          capture_output=True, text=True, timeout=seconds + 3, check=False)
        except (OSError, TimeoutExpired) as err:
            return (), dict(status=type(err).__name__)
        if not answer.exists() or process.returncode:
            return (), dict(status='solver_failed', returncode=process.returncode,
                            tail=(process.stderr or process.stdout)[-500:])
        rows = [line.split() for line in answer.read_text().splitlines()]
    status = next((' '.join(row[2:]) for row in rows if row[:2] == ['c', 'Status:']), 'unknown')
    raw = {int(row[1]) - 1: max(Fraction(0), Fraction(row[2 if integral else 3]).limit_denominator(4096))
           for row in rows if row and row[0] == 'j'}
    degrees = defaultdict(Fraction)
    for index, weight in raw.items():
        for site in groups[index].sites:
            degrees[site] += weight
    repair = max([Fraction(1), *degrees.values()])
    primal = tuple((groups[index], weight / repair) for index, weight in sorted(raw.items()) if weight)
    details = dict(status=status, primal_capacity_scale=str(repair),
                   rational_surplus=str(sum((weight * _surplus(group, floors) for group, weight in primal), Fraction())))
    if not integral:
        dual = {row_sites[int(row[1]) - 1]: max(Fraction(0), Fraction(row[4]).limit_denominator(4096))
                for row in rows if row and row[0] == 'i'}
        adjustment = repair_dual(groups, floors, dual)
        details.update(dual_repair=str(adjustment), dual_portfolio_upper=str(sum(dual.values(), Fraction())),
                       dual_weights={site: str(value) for site, value in dual.items() if value})
    return primal, details


def repair_dual(groups, floors, dual):
    adjustment = Fraction()
    for group in groups:
        deficit = _surplus(group, floors) - sum(dual.get(site, 0) for site in group.sites)
        if deficit > 0:
            site = group.sites[0]
            dual[site] = dual.get(site, Fraction()) + deficit
            adjustment += deficit
    return adjustment


def _weighted_records(weighted):
    return [dict(**asdict(group), coefficient=str(weight)) for group, weight in weighted]


def _terms(weighted):
    return [WeightedTerm(group.sites, group.lower, weight) for group, weight in weighted]


def search_weighted_columns(basis, incumbent, work, *, solver=None, solver_seconds=25, group_work=80_000,
                            small_cap=1500, broad_cap=240, marker_cap=450, marker_arity=2,
                            integer_compare=False):
    """Retain the complete incumbent while searching a bounded weighted portfolio."""
    if (basis.pins != incumbent.pins or min(group_work, small_cap, broad_cap, marker_cap) < 0 or
            solver_seconds < 1 or not 1 <= marker_arity <= 3):
        raise ValueError('invalid weighted search basis or allowance')
    start = time.monotonic()
    initial = work.left
    floors = {site: len(states) - 1 for site, states in basis.columns.items()}
    seed = _seed(incumbent, floors)
    coverage = {}
    counts = dict(screen_complete=False)
    measured = {}
    try:
        study = _Study(incumbent, work, group_work)
        coverage = _crossings(study)
        measured, counts = _candidate_groups(study, coverage, small_cap=small_cap, broad_cap=broad_cap,
                                             marker_cap=marker_cap, marker_arity=marker_arity)
    except ReplayLimit:
        pass
    portfolio = {group.sites: group for group in seed}
    for sites, group in measured.items():
        old = portfolio.get(sites)
        if old is None or group.lower > old.lower:
            portfolio[sites] = group
    groups = sorted(portfolio.values(), key=lambda group: group.sites)
    best = _greedy(groups, floors, seed)
    solver_info = {}
    if solver and groups:
        selected, solver_info = _exact_lp_weights(groups, floors, solver, solver_seconds)
        if weighted_floor(floors, _terms(selected)) > weighted_floor(floors, _terms(best)):
            best = selected
        if integer_compare:
            selected, integer_info = _exact_lp_weights(groups, floors, solver, solver_seconds, integral=True)
            solver_info['integer'] = integer_info
            if weighted_floor(floors, _terms(selected)) > weighted_floor(floors, _terms(best)):
                best = selected
    total = weighted_floor(floors, _terms(best))
    lower = max(incumbent.unconditional, ceil_fraction(total))
    if lower > basis.upper:
        raise ValueError('weighted column floor contradicts checked attainment')
    return dict(kind='weighted_original_columns_v1', inputs=basis.pins, upper=basis.upper,
                incumbent_lower=incumbent.unconditional, singleton_floor=sum(floors.values()), lower=lower,
                rational_total=str(total), weighted_lower=ceil_fraction(total), group_work=group_work,
                terms=_weighted_records(best), portfolio=[asdict(group) for group in groups],
                portfolio_groups=len(groups), fractional_terms=sum(weight.denominator != 1 for _, weight in best),
                crossing_pairs=sum(len(sites) for scope in coverage.values() for sites in scope.values()),
                search_options=dict(small_cap=small_cap, broad_cap=broad_cap, marker_cap=marker_cap,
                                    marker_arity=marker_arity),
                work=initial - work.left, wall_seconds=time.monotonic() - start, solver=solver_info, **counts)


def _group(record):
    return Group(tuple(record['sites']), record['lower'], record['method'], record['anchor'],
                 tuple(record['markers']), record['exact'])


def replay_weighted_columns(basis, incumbent, receipt, work=None):
    """Check every selected group and its exact fractional original-site accounting."""
    if (receipt['kind'] != 'weighted_original_columns_v1' or receipt['inputs'] != basis.pins or
            incumbent.pins != basis.pins or receipt['upper'] != basis.upper or
            receipt['incumbent_lower'] != incumbent.unconditional):
        raise ValueError('weighted proof uses another basis or starting partition')
    if work is None:
        work = Work(50_000_000)
    study = _Study(incumbent, work, receipt['group_work'])
    selected = []
    for record in receipt['terms']:
        group = _group(record)
        study.verify(group)
        selected.append((group, Fraction(record['coefficient'])))
    total = weighted_floor(study.floors, _terms(selected))
    lower = max(incumbent.unconditional, ceil_fraction(total))
    if (str(total) != receipt['rational_total'] or ceil_fraction(total) != receipt['weighted_lower'] or
            lower != receipt['lower'] or lower > basis.upper or sum(study.floors.values()) != receipt['singleton_floor']):
        raise ValueError('weighted proof total differs on replay')
    solver = receipt.get('solver', {})
    if 'dual_weights' in solver:
        dual = {int(site): Fraction(weight) for site, weight in solver['dual_weights'].items()}
        if any(site not in study.floors or weight < 0 for site, weight in dual.items()):
            raise ValueError('invalid portfolio dual coordinate or weight')
        if str(sum(dual.values(), Fraction())) != solver['dual_portfolio_upper'] or any(
                sum(dual.get(site, 0) for site in group.sites) < _surplus(group, study.floors)
                for group in map(_group, receipt['portfolio'])):
            raise ValueError('portfolio dual does not upper-bound the saved weighted packing')
    return dict(verified=True, lower=lower, upper=basis.upper, rational_total=str(total), terms=len(selected))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('receipt', type=Path)
    parser.add_argument('source', type=Path)
    parser.add_argument('source_splits', type=Path)
    parser.add_argument('partition', type=Path)
    parser.add_argument('--solver', help='installed GLPK command as a shell-style argument string')
    parser.add_argument('--solver-seconds', default=25, type=int)
    parser.add_argument('--integer-compare', action='store_true')
    parser.add_argument('--work', default=40_000_000, type=int)
    parser.add_argument('--group-work', default=80_000, type=int)
    parser.add_argument('--small-cap', default=1500, type=int)
    parser.add_argument('--broad-cap', default=240, type=int)
    parser.add_argument('--marker-cap', default=450, type=int)
    parser.add_argument('--marker-arity', default=2, choices=(1, 2, 3), type=int)
    parser.add_argument('--output', type=Path)
    parser.add_argument('--verify', type=Path)
    args = parser.parse_args()
    if args.work <= 0:
        parser.error('work allowance must be positive')
    basis = load_near_cutoff(args.receipt, args.source, args.source_splits)
    incumbent = replay_partition(basis, json.loads(args.partition.read_bytes()))
    work = Work(args.work)
    if args.verify:
        print(json.dumps(replay_weighted_columns(basis, incumbent, json.loads(args.verify.read_bytes()), work)))
        return
    result = search_weighted_columns(basis, incumbent, work, solver=split_command(args.solver) if args.solver else None,
                                     solver_seconds=args.solver_seconds, group_work=args.group_work,
                                     small_cap=args.small_cap, broad_cap=args.broad_cap, marker_cap=args.marker_cap,
                                     marker_arity=args.marker_arity, integer_compare=args.integer_compare)
    if args.output:
        args.output.write_text(json.dumps(result, indent=2) + '\n')
    print(json.dumps({key: value for key, value in result.items() if key not in ('terms', 'portfolio', 'solver')}))
    print(json.dumps({key: value for key, value in result['solver'].items() if key != 'dual_weights'}))


if __name__ == '__main__':
    main()
