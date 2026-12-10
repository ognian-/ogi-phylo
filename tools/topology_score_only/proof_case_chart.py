#!/usr/bin/env python3
"""Bound a cutoff proof case with exact, disjoint projected-region charts."""

import argparse
from collections import defaultdict
from dataclasses import dataclass
import json
from pathlib import Path
from types import SimpleNamespace

from cut_distance import cell_tree
from near_cutoff import load_near_cutoff, pin
from pruning import PruningCap
from refinement_chart import ChartCap, ScoreChart
from split_proof import conflict


def state_profiles(genomes, width):
    result = []
    for genome in genomes:
        masks = [0, 0, 0, 0]
        for coordinate in range(width):
            state = (genome >> (2 * coordinate)) & 3
            masks[state] |= 1 << coordinate
        result.append(tuple(masks))
    return tuple(result)


@dataclass(frozen=True)
class LocalScore:
    floor: int
    rows: dict | None
    status: str


class ProjectedCaseCharts:
    """Share actual join, production and pair work across one or more cases."""

    def __init__(self, universe, *, width=9, joins=600_000, rows=12_000,
                 productions=900_000, pairs=300_000, dominance=8):
        if min(width, rows) < 1 or min(joins, productions, pairs, dominance) < 0:
            raise ValueError('invalid projected chart allowance')
        self.universe = universe
        self.width = width
        self.join_limit = joins
        self.row_limit = rows
        self.production_limit = productions
        self.pair_limit = pairs
        self.dominance = dominance
        self.joins = self.productions = self.pairs = 0
        self.peak_rows = self.cells_exact = self.cells_open = self.pairs_exact = 0
        self.recent = []

    def stats(self):
        return dict(numeric_joins=self.joins, structural_visits=self.productions,
                    exterior_profile_pairs=self.pairs, peak_profile_rows=self.peak_rows,
                    local_exact=self.cells_exact, local_open=self.cells_open, edge_exact=self.pairs_exact,
                    limits=dict(max_distinct=self.width, joins=self.join_limit, rows=self.row_limit,
                                structural=self.production_limit, pairs=self.pair_limit))

    def local(self, genomes, width, held=0):
        extent = len(genomes)
        unique_floor = max(0, extent - 1)
        if not extent:
            return LocalScore(0, None, 'empty_component')
        if held + extent > self.row_limit:
            return LocalScore(unique_floor, None, 'row_cap')
        if extent > self.width:
            return LocalScore(unique_floor, None, 'width_cap')
        terminals = state_profiles(genomes, width)
        if extent == 1:
            self.peak_rows = max(self.peak_rows, held + 1)
            return LocalScore(0, {terminals[0]: 0}, 'exact')
        full = (1 << extent) - 1
        remaining_joins = self.join_limit - self.joins
        remaining_production = self.production_limit - self.productions
        if min(remaining_joins, remaining_production) <= 0:
            return LocalScore(unique_floor, None, 'work_cap')
        options = SimpleNamespace(prune='none', cutoff=None, forbidden=(), dominance=self.dominance,
                                  join_cap=remaining_joins, row_cap=self.row_limit - held - extent,
                                  production_cap=remaining_production)
        chart = ScoreChart(terminals, terminals[0], (1 << width) - 1,
                           {full: tuple(1 << i for i in range(extent))}, options)
        try:
            root = chart.eval(full)
        except (ChartCap, PruningCap) as stop:
            root = None
            status = str(stop)
        finally:
            self.joins += chart.joins
            self.productions += chart.subset_visits + chart.production_visits
            self.peak_rows = max(self.peak_rows, held + extent + chart.created_rows)
        if root is None:
            return LocalScore(unique_floor, None, status)
        if not root:
            raise ValueError('an unconstrained local chart produced no topology')
        return LocalScore(max(unique_floor, min(root.values())), root, 'exact')

    def price_edge(self, left, right, width):
        if left.rows is None or right.rows is None:
            return None
        mask = (1 << width) - 1
        best = None
        for lrow, first in left.rows.items():
            for rrow, second in right.rows.items():
                if self.pairs == self.pair_limit:
                    return None
                self.pairs += 1
                shared = ((lrow[0] & rrow[0]) | (lrow[1] & rrow[1]) |
                          (lrow[2] & rrow[2]) | (lrow[3] & rrow[3]))
                price = first + second + (mask ^ shared).bit_count()
                best = price if best is None else min(best, price)
        self.pairs_exact += 1
        return best

    def strengthen(self, block, required, forbidden, _cells):
        """Compatible with NearCutoff.floor/assess's independent floor hook."""
        cells, children = cell_tree(tuple(sorted(required)), self.universe)
        forbidden = frozenset(forbidden)
        removal_mask = 0
        removed = []
        for site, split, bits in block.binary:
            if split in forbidden or any(conflict(split, forced) for forced in required):
                removal_mask |= bits
                removed.append(site)
        # Removed binary coordinates are paid for separately. All charts
        # below keep only their disjoint residual block coordinates.
        projected = defaultdict(int)
        for genome, tips in block.projected.items():
            projected[genome & ~removal_mask] |= tips
        width = len(block.coordinates)
        local = []
        held = 0
        for cell in cells:
            genomes = tuple(sorted(genome for genome, mask in projected.items() if mask & cell))
            checked = self.local(genomes, width, held)
            if checked.rows is not None:
                held += len(checked.rows)
                self.cells_exact += 1
            elif checked.status != 'empty_component':
                self.cells_open += 1
            local.append(checked)

        # A selected edge uses the entire two incident cut components.
        # A matching prevents sharing one component's mutations between two
        # such terms. Tree DP picks the best exact local gains.
        free, used, choices = [], [], []
        edge_prices = []
        for parent, candidates in enumerate(children):
            subtotal = sum(free[child] for child in candidates)
            gain, pick = 0, -1
            for child in candidates:
                price = self.price_edge(local[parent], local[child], width)
                if price is None:
                    continue
                extra = price - local[parent].floor - local[child].floor
                if extra < 0:
                    raise ValueError('coherent edge score fell below its independent exact floors')
                if extra:
                    edge_prices.append((parent, child, price, extra))
                improved = extra + used[child] - free[child]
                if improved > gain:
                    gain, pick = improved, child
            free.append(subtotal + gain)
            used.append(subtotal)
            choices.append(pick)

        independent_cells = sum(cell.floor for cell in local)
        residual = max(len(projected) - 1, independent_cells + free[-1])
        floor = 2 * len(removed) + residual
        if floor > block.lower:
            kept = []
            stack = [(len(cells) - 1, False)]
            while stack:
                node, charged = stack.pop()
                selected = choices[node] if not charged else -1
                if selected != -1:
                    kept.append((node, selected))
                for child in children[node]:
                    stack.append((child, child == selected))
            paid_edges = {(parent, child) for parent, child in kept}
            self.recent.append(dict(block=block.index, coordinates=block.coordinates, removed_binary=removed,
                                    local=[(hex(mask), cell.floor, cell.status) for mask, cell in zip(cells, local)],
                                    chart_edges=[row for row in edge_prices if row[:2] in paid_edges],
                                    matching_gain=free[-1], local_floor=independent_cells, floor=floor))
        return floor

    def case(self, basis, required, forbidden):
        self.recent = []
        control = basis.floor(required, forbidden, detail=True)
        measured = basis.floor(required, forbidden, strengthen=self.strengthen, detail=True)
        baseline = {row['block']: row['lower'] for row in control.get('blocks', ())}
        rows = [row for row in self.recent if row['floor'] > baseline.get(row['block'], basis.blocks[row['block']].lower)]
        return dict(control=control['lower'], lower=max(control['lower'], measured['lower']),
                    replacement_floor=measured['lower'], residual_cover=measured['cover'],
                    extra=measured['extra'], paid=measured.get('paid', 0), blocks=rows)


def checked_assumptions(basis, prior, target):
    keys = ('source', 'receipt', 'source_splits')
    pinned = (prior['input_file_sha256'], prior['receipt_sha256'], prior['source_splits_sha256'])
    if any(basis.pins[key]['sha256'] != digest for key, digest in zip(keys, pinned, strict=True)):
        raise ValueError('prior proof and current chart observations differ')
    required, forbidden, refused = [], [], []
    for row in prior['trials']:
        split = int(row['split'], 16)
        if row['absent'] > target:
            replayed = basis.floor(forbidden=(split,))['lower']
            if replayed > target:
                required.append(split)
            else:
                refused.append(('absence', hex(split), replayed))
        if row['present'] > target:
            replayed = basis.floor(required=(split,))['lower']
            if replayed > target:
                forbidden.append(split)
            else:
                refused.append(('presence', hex(split), replayed))
    return tuple(sorted(set(required))), tuple(sorted(set(forbidden))), tuple(refused)


def choose_pivot(basis, prior, required, forbidden, site=None):
    blocked = set(required) | set(forbidden)
    if site:
        states = basis.columns.get(site, ())
        if len(states) != 2:
            raise ValueError('a pivot coordinate needs to be binary')
        mask, = (side for side in states if not side & basis.reference_bit)
        if mask in blocked or not 1 < mask.bit_count() < basis.full.bit_count() or any(
                conflict(mask, forced) for forced in required):
            raise ValueError('pivot must be undecided and compatible with the mandatory scaffold')
        return mask
    probes = []
    for row in prior['trials']:
        mask = int(row['split'], 16)
        if mask not in blocked and all(not conflict(mask, forced) for forced in required):
            branch = basis.assess(mask, required, forbidden)
            probes.append((branch['lower'], branch['present']['lower'], branch['omitted']['lower'], mask))
            if len(probes) == 12:
                break
    return max(probes)[-1] if probes else 0


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('receipt', type=Path)
    parser.add_argument('source', type=Path)
    parser.add_argument('source_splits', type=Path)
    parser.add_argument('prior_proof', type=Path)
    parser.add_argument('--target', type=int, required=True)
    parser.add_argument('--output', type=Path, required=True)
    parser.add_argument('--pivot-site', type=int)
    parser.add_argument('--max-distinct', type=int, default=9)
    parser.add_argument('--joins', type=int, default=600_000)
    parser.add_argument('--rows', type=int, default=12_000)
    parser.add_argument('--productions', type=int, default=900_000)
    parser.add_argument('--pairs', type=int, default=300_000)
    args = parser.parse_args()
    basis = load_near_cutoff(args.receipt, args.source, args.source_splits)
    prior = json.loads(args.prior_proof.read_text())
    target = args.target
    if target < 0 or target >= basis.upper:
        parser.error('the target must be an improving integer score')
    required, forbidden, refused = checked_assumptions(basis, prior, target)
    # Split the allowance between the parent case and the possible two
    # child cases. Unspent work returns to the remaining cases. Each chart
    # frees its live profiles before the next case takes the same row cap.
    measurements = {'joins': 'numeric_joins', 'productions': 'structural_visits', 'pairs': 'exterior_profile_pairs'}
    remaining = {key: getattr(args, key) for key in measurements}
    if min(remaining.values()) < 1:
        parser.error('the work allowances must be positive')

    def run_case(fixed, absent, parts):
        budget = {key: limit // parts for key, limit in remaining.items()}
        charts = ProjectedCaseCharts(basis.universe, width=args.max_distinct, rows=args.rows, **budget)
        checked = charts.case(basis, fixed, absent)
        stats = charts.stats()
        for key, metric in measurements.items():
            remaining[key] -= stats[metric]
        checked['stats'] = stats
        return checked

    control = run_case(required, forbidden, 3)
    result = dict(target=target, upper=basis.upper, original_unconditional=basis.unconditional,
                  required=list(map(hex, required)), forbidden=list(map(hex, forbidden)),
                  refused_claims=refused, source=basis.pins, prior=pin(args.prior_proof),
                  aggregated=control, branch=None)
    lower = control['lower']
    if lower <= target or args.pivot_site:
        pivot = choose_pivot(basis, prior, required, forbidden, args.pivot_site)
        if pivot:
            present = run_case((*required, pivot), forbidden, 2)
            omitted = run_case(required, (*forbidden, pivot), 1)
            union = min(present['lower'], omitted['lower'])
            lower = max(lower, union)
            result['branch'] = dict(split=hex(pivot), present=present, omitted=omitted, exhaustive_floor=union)
    stats = {metric: getattr(args, key) - remaining[key] for key, metric in measurements.items()}
    stats['peak_profile_rows'] = max(case['stats']['peak_profile_rows'] for case in
                                     ([control, present, omitted] if result['branch'] else [control]))
    stats['limits'] = {key: getattr(args, key) for key in (*measurements, 'rows', 'max_distinct')}
    result.update(conditional_lower=lower, excludes_target=lower > target,
                  unconditional_lower=max(basis.unconditional, min(lower, target + 1)), stats=stats)
    args.output.parent.mkdir(parents=True, exist_ok=True)
    with args.output.open('x') as out:
        json.dump(result, out, indent=2)
        out.write('\n')
    print(json.dumps({key: value for key, value in result.items() if key in
                      ('target', 'upper', 'conditional_lower', 'excludes_target', 'unconditional_lower', 'stats')}, indent=2))


if __name__ == '__main__':
    main()
