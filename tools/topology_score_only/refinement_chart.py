"""Bounded exact score chart for fixed clade scaffolds proposed by a Source DAG."""

import argparse
from collections import Counter
import csv
from hashlib import sha256
import json
from math import prod
from pathlib import Path
import sys
import time

from outside import OutsideDemand
from pruning import PrejoinPruner, PruningCap


class ChartCap(Exception):
    pass


def hierarchy(clades, full):
    regions = clades | {full}
    children = {}
    for cover in regions:
        sub = sorted((value for value in regions if value != cover and value & cover == value),
                     key=lambda value: (-value.bit_count(), value))
        used = 0
        child = []
        for value in sub:
            if value & used:
                assert value & used == value, 'incompatible scaffold'
                continue
            child.append(value)
            used |= value
        free = cover ^ used
        while free:
            leaf = free & -free
            child.append(leaf)
            free ^= leaf
        children[cover] = child
    return children


class ScoreChart:
    def __init__(self, terminals, reference, all_sites, children, options):
        self.terminals = terminals
        self.reference = reference
        self.all_sites = all_sites
        self.children = children
        self.options = options
        self.cutoff = getattr(options, 'cutoff', None)
        self.forbidden = frozenset(getattr(options, 'forbidden', ()))
        self.prune = getattr(options, 'prune', 'none')
        self.outside = self.pruner = None
        self.forbidden_cells = 0
        if self.prune != 'none':
            if self.cutoff is None:
                raise ValueError('prejoin pruning requires a whole-score cutoff')
            self.outside = OutsideDemand(terminals, reference, all_sites, children)
            self.pruner = PrejoinPruner(all_sites, self.cutoff, mode=self.prune,
                                        chunk_size=getattr(options, 'chunk_size', 32),
                                        probe_cap=getattr(options, 'probe_cap', None))
        self.joins = 0
        self.cells = 0
        self.created_rows = 0
        self.frontier_max = 0
        self.dominance_checks = 0
        self.dominated = 0
        self.equal_or_dearer = 0
        self.current_region = 0
        self.current_pieces = 0
        self.used_subset = 0

    def join(self, first, second, result, dominators, exterior):
        mask = self.all_sites
        pairs = (self.pruner.pairs(first, second, exterior) if self.pruner else
                 ((left, cost_a, right, cost_b) for left, cost_a in first.items()
                  for right, cost_b in second.items()))
        for (a0, a1, a2, a3), cost_a, (b0, b1, b2, b3), cost_b in pairs:
            if self.joins >= self.options.join_cap:
                raise ChartCap('join_cap')
            self.joins += 1
            n0, n1, n2, n3 = a0 & b0, a1 & b1, a2 & b2, a3 & b3
            union = mask ^ (n0 | n1 | n2 | n3)
            key = (n0 | ((a0 | b0) & union), n1 | ((a1 | b1) & union),
                   n2 | ((a2 | b2) & union), n3 | ((a3 | b3) & union))
            cost = cost_a + cost_b + union.bit_count()
            previous = result.get(key)
            if previous is not None and previous <= cost:
                self.equal_or_dearer += 1
                continue
            if dominators and self.is_dominated(key, cost, dominators):
                self.dominated += 1
                continue
            if previous is None:
                if self.created_rows >= self.options.row_cap:
                    raise ChartCap('row_cap')
                self.created_rows += 1
            result[key] = cost
            if len(result) > self.frontier_max:
                self.frontier_max = len(result)
            if self.options.dominance and (len(dominators) < self.options.dominance or cost < dominators[-1][0]):
                dominators.append((cost, key))
                dominators.sort()
                del dominators[self.options.dominance:]

    def is_dominated(self, candidate, cost, dominators):
        for cheaper, other in dominators:
            if cheaper > cost:
                break
            self.dominance_checks += 1
            extra = (candidate[0] & ~other[0]) | (candidate[1] & ~other[1]) | (candidate[2] & ~other[2]) | (candidate[3] & ~other[3])
            if cheaper + extra.bit_count() <= cost:
                return True
        return False

    def eval(self, cover):
        if cover in self.forbidden:
            self.forbidden_cells += 1
            return {}
        if cover & (cover - 1) == 0:
            return {self.terminals[cover.bit_length() - 1]: 0}
        child = self.children[cover]
        tables = {1 << index: self.eval(piece) for index, piece in enumerate(child)}
        self.current_region = cover.bit_count()
        self.current_pieces = len(child)
        full = (1 << len(child)) - 1
        outside = self.outside.region(cover, child) if self.outside else None
        # A forbidden clade can appear only in the lowest scaffold region
        # containing it, and only if it is a union of that region's children.
        forbidden_subsets = set()
        for clade in self.forbidden:
            if clade & cover != clade:
                continue
            local = 0
            for index, piece in enumerate(child):
                if piece & clade == piece:
                    local |= 1 << index
                elif piece & clade:
                    local = 0
                    break
            if local:
                forbidden_subsets.add(local)
        for subset in range(1, full + 1):
            if subset in tables:
                continue
            self.used_subset = subset.bit_count()
            if subset in forbidden_subsets:
                self.forbidden_cells += 1
                tables[subset] = {}
                continue
            result = {}
            dominators = []
            anchor = subset & -subset
            left = (subset - 1) & subset
            exterior = outside.message(subset) if outside else None
            while left:
                if left & anchor:
                    self.join(tables[left], tables[subset ^ left], result, dominators, exterior)
                left = (left - 1) & subset
            self.cells += 1
            tables[subset] = result
        return tables[full]

    def price_root(self, frontier):
        a, c, g, t = self.reference
        return min(cost + (self.all_sites ^ ((a & pa) | (c & pc) | (g & pg) | (t & pt))).bit_count()
                   for (pa, pc, pg, pt), cost in frontier.items()) if frontier else None


def count_refinements(children):
    arities = Counter(map(len, children.values()))
    assert all(arity >= 2 for arity in arities)
    return arities, prod(prod(range(1, 2 * arity - 2, 2)) ** count for arity, count in arities.items())


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('evidence_dir', type=Path)
    parser.add_argument('--replay-dir', type=Path,
                        default=Path(__file__).resolve().parents[2] / 'tests/topology_certify')
    parser.add_argument('scaffold', choices=('selected', 'consensus'))
    parser.add_argument('--join-cap', type=int, default=1_000_000)
    parser.add_argument('--row-cap', type=int, default=50_000)
    parser.add_argument('--dominance', type=int, default=0)
    parser.add_argument('--retain-extra', type=int, default=0)
    parser.add_argument('--cutoff', type=int)
    parser.add_argument('--prune', choices=('none', 'cost', 'demand', 'group'), default='none')
    parser.add_argument('--chunk-size', type=int, default=32)
    parser.add_argument('--probe-cap', type=int)
    parser.add_argument('--split-site', type=int)
    parser.add_argument('--branch', choices=('present', 'omitted'))
    parser.add_argument('--label', default='')
    options = parser.parse_args()
    if (options.split_site is None) != (options.branch is None):
        parser.error('--split-site and --branch are required together')
    if options.prune != 'none' and options.cutoff is None:
        parser.error('--prune requires --cutoff')
    if options.chunk_size < 1 or (options.probe_cap is not None and options.probe_cap < 1):
        parser.error('prejoin limits must be positive')
    sys.path.insert(0, str(options.replay_dir))
    from replay import Work, bound, check_identity, native, parse_tree, receipt, sparse_score

    start = time.monotonic()
    work = options.evidence_dir.resolve()
    census = json.loads((work / 'census.json').read_text())
    source_path = Path(census['source']['path'])
    assert sha256(source_path.read_bytes()).hexdigest() == census['source']['sha256']
    source = native(source_path)
    _, receipt_pin = census['inputs']
    source_receipt = Path(receipt_pin['path']).read_bytes()
    assert sha256(source_receipt).hexdigest() == receipt_pin['sha256']
    header, receipts = receipt(source_receipt.decode())
    selected = parse_tree(source, receipts['topology_certify_choice'], header['source_sha256'])
    observations = selected[0]
    check_identity(header, observations, source.reference, source.reference_id)
    source_total, actual_ua = sparse_score(source, selected, Work(20_000_000))
    assert (source_total, actual_ua) == (header['source_total'], header['source_actual_ua'])
    names = sorted(observations)
    assert (work / 'name-ranks.txt').read_text().splitlines() == [name.decode() for name in names]
    coordinates = sorted(bound['original_partitions'](observations, source.reference.upper()))
    rank = {site: i for i, site in enumerate(coordinates)}
    reference = [0] * 4
    for i, coordinate in enumerate(coordinates):
        reference[b'ACGT'.index(source.reference[coordinate - 1:coordinate].upper())] |= 1 << i
    terminals = []
    for name in names:
        states = reference.copy()
        for coordinate, observed in observations[name]:
            i = rank[coordinate]
            bit = 1 << i
            old = b'ACGT'.index(source.reference[coordinate - 1:coordinate].upper())
            states[old] ^= bit
            states[observed.bit_length() - 1] |= bit
        terminals.append(tuple(states))

    proposals = work / 'source-splits.tsv'
    proposal_sha = sha256(proposals.read_bytes()).hexdigest()
    if 'source_splits' in census:
        assert proposal_sha == census['source_splits']['sha256']
    with proposals.open() as stream:
        candidates = list(csv.DictReader(stream, delimiter='\t'))
    keep = {int(row['clade_mask'], 16) for row in candidates
            if (row['selected'] == '1' if options.scaffold == 'selected' else row['source_count'] == row['source_total'])}
    full = (1 << len(names)) - 1
    selected = {int(row['clade_mask'], 16) for row in candidates if row['selected'] == '1'}
    proposed = []
    for _ in range(options.retain_extra):
        children = hierarchy(keep, full)
        gains = []
        for candidate in selected - keep:
            parent = min((region for region in children if candidate & region == candidate), key=int.bit_count)
            pieces = children[parent]
            grouped = [piece for piece in pieces if piece & candidate]
            assert all(piece & candidate == piece for piece in grouped)
            assert 2 <= len(grouped) < len(pieces)
            gain = 3 ** len(pieces) - 3 ** (len(pieces) - len(grouped) + 1) - 3 ** len(grouped)
            gains.append((gain, candidate))
        if not gains:
            break
        _, choice = max(gains)
        keep.add(choice)
        proposed.append(hex(choice))
    split = 0
    omitted_refinements = 0
    options.forbidden = set()
    if options.branch:
        matching = [row for row in candidates if str(options.split_site) in row['original_columns'].split(',')]
        if len(matching) != 1:
            parser.error('split site must identify one binary split in the Source census')
        split = int(matching[0]['clade_mask'], 16)
        if split in keep:
            parser.error('split must be undecided in the retained scaffold')
        present = hierarchy(keep | {split}, full)
        if options.branch == 'present':
            keep.add(split)
        else:
            options.forbidden.add(split)
            _, omitted_refinements = count_refinements(present)
    children = hierarchy(keep, full)
    arities, refinements = count_refinements(children)
    refinements -= omitted_refinements
    chart = ScoreChart(terminals, reference, (1 << len(coordinates)) - 1, children, options)
    result = dict(scaffold=options.scaffold, retained_splits=len(keep), active_original_columns=len(coordinates),
                  additional_selected_split_masks=proposed,
                  arities=dict(sorted(arities.items())), binary_refinements=refinements,
                  split_site=options.split_site, branch=options.branch, split_mask=hex(split) if split else None,
                  cutoff=options.cutoff, pruning_mode=options.prune,
                  globally_forced_splits_assumed=0, input_dag_span_min=source_total, join_cap=options.join_cap,
                  row_cap=options.row_cap, dominance_limit=options.dominance, source=census['source'],
                  source_splits_sha256=proposal_sha)
    try:
        roots = chart.eval(full)
        minimum = chart.price_root(roots)
        if options.cutoff is None:
            result.update(status='exact_in_scaffold' if minimum is not None else 'empty_scaffold', exact_total=minimum)
        elif minimum is None or minimum > options.cutoff:
            result.update(status='target_excluded', conditional_lower=options.cutoff + 1)
        else:
            result.update(status='target_feasible', exact_total=minimum)
        result['root_profiles'] = len(roots)
    except (ChartCap, PruningCap) as limit:
        result.update(status=str(limit), open_region_leaves=chart.current_region, open_region_arity=chart.current_pieces,
                      open_cell_arity=chart.used_subset)
    result.update(numeric_joins=chart.joins, completed_cells=chart.cells, new_profile_rows=chart.created_rows,
                  max_frontier=chart.frontier_max, equal_or_dearer=chart.equal_or_dearer,
                  dominance_checks=chart.dominance_checks, dominated=chart.dominated,
                  forbidden_cells=chart.forbidden_cells,
                  elapsed_seconds=time.monotonic() - start)
    if chart.pruner:
        result.update(pruning=chart.pruner.metrics(), outside=chart.outside.stats())
    text = json.dumps(result, indent=2) + '\n'
    (work / f'refinement-{options.scaffold}{options.label}.json').write_text(text)
    print(text, end='')


if __name__ == '__main__':
    main()
