"""Bounded exact score chart for fixed clade scaffolds proposed by a Source DAG."""

import argparse
from collections import Counter
import csv
from dataclasses import dataclass
from hashlib import sha256
import json
from math import prod
from pathlib import Path
import sys
import time
from types import SimpleNamespace

from coherent_gate import CoherentCell, CoherentGate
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
        self.coherent = self.coherent_gate = None
        self.reuse = None
        self.coherent_owner = getattr(options, 'coherent_owner', None)
        self.forbidden_cells = 0
        self.production_cap = getattr(options, 'production_cap', None)
        if self.production_cap is not None and self.production_cap < 0:
            raise ValueError('negative structural work cap')
        if self.prune != 'none':
            if self.cutoff is None:
                raise ValueError('prejoin pruning requires a whole-score cutoff')
            self.outside = OutsideDemand(terminals, reference, all_sites, children)
            self.pruner = PrejoinPruner(all_sites, self.cutoff, mode=self.prune,
                                        chunk_size=getattr(options, 'chunk_size', 32),
                                        probe_cap=getattr(options, 'probe_cap', None),
                                        cache_rows=getattr(options, 'cache_rows', 65_536))
        if self.coherent_owner is not None:
            if self.cutoff is None or self.coherent_owner not in children:
                raise ValueError('coherent pricing requires a cutoff and one retained connector')
            from coherent_outside import CoherentOutside

            self.coherent = CoherentOutside(terminals, reference, all_sites, children,
                                             join_cap=options.coherent_join_cap,
                                             row_cap=options.coherent_row_cap,
                                             dominance_limit=options.dominance)
            self.coherent_gate = CoherentGate(all_sites, self.cutoff, options.coherent_probe_cap)
        frontier_cache = getattr(options, 'frontier_cache', None)
        if frontier_cache is not None and self.coherent is None:
            self.reuse = frontier_cache.bind(children, self.forbidden, self.cutoff, self.prune,
                                             terminals, reference, all_sites)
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
        self.current_cover = 0
        self.current_subset = 0
        self.current_cell_productions = 0
        self.subset_visits = 0
        self.production_visits = 0
        self.empty_productions = 0
        self.excluded_regions = 0

    def check_production_cap(self):
        if self.production_cap is not None and self.subset_visits + self.production_visits >= self.production_cap:
            raise ChartCap('production_cap')

    def join(self, first, second, result, dominators, exterior, coherent=None):
        mask = self.all_sites
        pairs = (self.pruner.pairs(first, second, exterior) if self.pruner else
                 ((left, cost_a, right, cost_b) for left, cost_a in first.items()
                  for right, cost_b in second.items()))
        for (a0, a1, a2, a3), cost_a, (b0, b1, b2, b3), cost_b in pairs:
            if coherent is not None and not coherent.accepts(
                    (a0, a1, a2, a3), (b0, b1, b2, b3), cost_a + cost_b):
                continue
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
        key = None
        outside = None
        if self.reuse is not None:
            outside = self.outside.region(cover, child) if self.outside else None
            exterior = outside.message((1 << len(child)) - 1) if outside else None
            key = self.reuse.key(cover, exterior)
            hit = self.reuse.get(key)
            if hit is not None:
                return hit
        tables = {}
        for index, piece in enumerate(child):
            rows = self.eval(piece)
            if not rows:
                # Every refinement uses each retained child. An exactly
                # excluded child makes the whole region empty at this cutoff.
                self.excluded_regions += 1
                result = {}
                break
            tables[1 << index] = rows
        else:
            if self.pruner:
                self.pruner.begin_region()
            try:
                result = self.eval_region(cover, child, tables, outside)
            finally:
                if self.pruner:
                    self.pruner.end_region()
        if self.reuse is not None:
            self.reuse.put(key, result)
        return result

    def eval_region(self, cover, child, tables, outside):
        self.current_region = cover.bit_count()
        self.current_pieces = len(child)
        self.current_cover = cover
        full = (1 << len(child)) - 1
        if outside is None and self.outside:
            outside = self.outside.region(cover, child)
        coherent = self.coherent.region(cover, child) if cover == self.coherent_owner else None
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
            self.current_subset = subset
            self.current_cell_productions = 0
            self.check_production_cap()
            self.subset_visits += 1
            if subset in forbidden_subsets:
                self.forbidden_cells += 1
                tables[subset] = {}
                continue
            result = {}
            dominators = []
            anchor = subset & -subset
            siblings = subset ^ anchor
            part = (siblings - 1) & siblings
            prepared = False
            exterior = bank = None
            # Enumerate unordered binary productions with the least child
            # fixed on the left. This skips the duplicate orientation.
            while True:
                self.check_production_cap()
                self.production_visits += 1
                self.current_cell_productions += 1
                first, second = tables[part | anchor], tables[siblings ^ part]
                if first and second:
                    if not prepared:
                        exterior = outside.message(subset) if outside else None
                        if coherent and (full ^ subset).bit_count() <= self.options.coherent_complement:
                            bank = CoherentCell(self.coherent_gate, coherent, subset)
                        prepared = True
                    self.join(first, second, result, dominators, exterior, bank)
                else:
                    self.empty_productions += 1
                if not part:
                    break
                part = (part - 1) & siblings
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


def count_allowed_refinements(keep, forbidden, full):
    # Inclusion/exclusion applies only to counts, not score composition.
    # Incompatible clades have an empty intersection of refinement families.
    terms = [(1, keep)]
    for split in sorted(forbidden):
        terms += [(-sign, clades | {split}) for sign, clades in terms
                  if all((split & other) in (0, split, other) for other in clades)]
    return sum(sign * count_refinements(hierarchy(clades, full))[1] for sign, clades in terms)


@dataclass(frozen=True)
class RefinementInput:
    terminals: tuple
    reference: tuple
    all_sites: int
    full: int
    active_columns: int
    consensus_splits: frozenset
    selected_splits: frozenset
    split_sites: dict
    source_total: int
    source: dict
    proposal_sha256: str
    receipt_sha256: str
    observations_sha256: str
    reference_sha256: str


@dataclass(frozen=True)
class RefinementDomain:
    keep: frozenset
    forbidden: frozenset
    children: dict
    arities: dict
    binary_refinements: int
    additional_splits: tuple
    released_splits: tuple
    omitted_split: int | None
    split_mask: int | None


def refinement_domain(basis, *, scaffold='consensus', release_masks=(), omit_release=False,
                      retain_extra=0, split_site=None, branch=None):
    if scaffold not in ('selected', 'consensus') or retain_extra < 0:
        raise ValueError('unknown scaffold or negative additional split count')
    if (split_site is None) != (branch is None) or branch not in (None, 'present', 'omitted'):
        raise ValueError('split site and a valid branch are required together')
    keep = set(basis.selected_splits if scaffold == 'selected' else basis.consensus_splits)
    proposed = []
    for _ in range(retain_extra):
        children = hierarchy(keep, basis.full)
        gains = []
        for candidate in basis.selected_splits - keep:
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
        proposed.append(choice)

    releases = tuple(release_masks)
    if omit_release and not releases:
        raise ValueError('omitting a release requires at least one released split')
    for split in releases:
        if split not in keep:
            raise ValueError('each release mask must be a distinct retained scaffold split')
        keep.remove(split)
    omitted = releases[-1] if omit_release else None
    forbidden = {omitted} if omitted is not None else set()
    split = None
    if branch:
        split = basis.split_sites.get(split_site)
        if split is None:
            raise ValueError('split site must identify one binary split in the Source census')
        if split in keep:
            raise ValueError('split must be undecided in the retained scaffold')
        if omit_release and split in releases[:-1]:
            raise ValueError('an earlier released split must stay free in the omission case')
        if branch == 'present':
            if split in forbidden or any((split & clade) not in (0, clade, split) for clade in keep):
                raise ValueError('presence conflicts with the retained or omitted scaffold')
            keep.add(split)
        else:
            forbidden.add(split)
    children = hierarchy(keep, basis.full)
    arities, refinements = count_refinements(children)
    if forbidden:
        refinements = count_allowed_refinements(keep, forbidden, basis.full)
    return RefinementDomain(frozenset(keep), frozenset(forbidden), children, arities,
                            refinements, tuple(proposed), releases, omitted, split)


def load_refinement_input(evidence_dir, replay_dir=None):
    """Check and load the original observations and scaffold proposals once."""
    if replay_dir is None:
        replay_dir = Path(__file__).resolve().parents[2] / 'tests/topology_certify'
    replay_path = str(replay_dir)
    if replay_path not in sys.path:
        sys.path.insert(0, replay_path)
    from replay import Work, bound, check_identity, native, parse_tree, receipt, sparse_score

    work = Path(evidence_dir).resolve()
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
    named_rank = {name: index for index, name in enumerate(names)}
    original_partitions = bound['original_partitions']({name: observations[name] for name in names},
                                                       source.reference.upper())
    coordinates = sorted(original_partitions)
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
    consensus_splits = set()
    selected_splits = set()
    split_sites = {}
    full = (1 << len(names)) - 1
    reference_tip = full + 1
    for row in candidates:
        split = int(row['clade_mask'], 16)
        if row['source_count'] == row['source_total']:
            consensus_splits.add(split)
        if row['selected'] == '1':
            selected_splits.add(split)
        for coordinate in filter(None, row['original_columns'].split(',')):
            site = int(coordinate)
            if site in split_sites:
                raise ValueError('one original column identifies two split proposals')
            partition = original_partitions.get(site, ())
            if len(partition) != 2 or split not in partition or split & reference_tip:
                raise ValueError('proposal does not display its claimed original binary site')
            split_sites[site] = split
    witnessed_splits = set()
    _, chosen_children, root, _, _ = selected

    def cover(node):
        parts = chosen_children[node]
        if not parts:
            return 1 << named_rank[source.names[node]]
        mask = 0
        for child in parts:
            nested = cover(child)
            if nested & mask:
                raise ValueError('attained derivation repeats a named observation')
            mask |= nested
        if mask.bit_count() > 1 and mask != full:
            witnessed_splits.add(mask)
        return mask

    if cover(root) != full or selected_splits != witnessed_splits or not consensus_splits <= witnessed_splits:
        raise ValueError('split census does not match the checked attainable Source derivation')
    return RefinementInput(tuple(terminals), tuple(reference), (1 << len(coordinates)) - 1,
                           full, len(coordinates), frozenset(consensus_splits),
                           frozenset(selected_splits), split_sites, source_total, census['source'],
                           proposal_sha, receipt_pin['sha256'], header['observations_sha256'],
                           header['reference_sha256'])


def run_refinement(basis, *, scaffold='consensus', release_masks=(), omit_release=False,
                   retain_extra=0, split_site=None, branch=None, cutoff=None, prune='none',
                   join_cap=1_000_000, row_cap=50_000, dominance=0, production_cap=3_000_000,
                   chunk_size=32, probe_cap=None, coherent_owner=None, coherent_complement=3,
                   coherent_join_cap=300_000, coherent_row_cap=30_000, coherent_probe_cap=1_000_000,
                   cache_rows=65_536, frontier_cache=None):
    """Evaluate one pinned domain. A capped result leaves that domain open."""
    if min(join_cap, row_cap, dominance, coherent_complement, coherent_join_cap, coherent_row_cap,
           coherent_probe_cap, cache_rows) < 0:
        raise ValueError('chart limits must be nonnegative')
    if chunk_size < 1 or (probe_cap is not None and probe_cap < 1):
        raise ValueError('prejoin limits must be positive')
    start = time.monotonic()
    domain = refinement_domain(basis, scaffold=scaffold, release_masks=release_masks, omit_release=omit_release,
                               retain_extra=retain_extra, split_site=split_site, branch=branch)
    options = SimpleNamespace(forbidden=domain.forbidden, cutoff=cutoff, prune=prune, join_cap=join_cap,
                              row_cap=row_cap, dominance=dominance, production_cap=production_cap,
                              chunk_size=chunk_size, probe_cap=probe_cap, coherent_owner=coherent_owner,
                              coherent_complement=coherent_complement, coherent_join_cap=coherent_join_cap,
                              coherent_row_cap=coherent_row_cap, coherent_probe_cap=coherent_probe_cap,
                              cache_rows=cache_rows, frontier_cache=frontier_cache)
    chart = ScoreChart(basis.terminals, basis.reference, basis.all_sites, domain.children, options)
    released = [hex(split) for split in domain.released_splits]
    retained = [hex(split) for split in sorted(domain.keep)]
    forbidden = [hex(split) for split in sorted(domain.forbidden)]
    domain_pin = json.dumps([basis.observations_sha256, basis.reference_sha256, retained, forbidden],
                            separators=(',', ':')).encode('ascii')
    possible_cells = sum(count * ((1 << width) - width - 1) for width, count in domain.arities.items())
    possible_productions = sum(count * (3 ** width - (2 << width) + 1) // 2
                               for width, count in domain.arities.items())
    result = dict(scaffold=scaffold, retained_splits=len(domain.keep), active_original_columns=basis.active_columns,
                  additional_selected_split_masks=[hex(split) for split in domain.additional_splits],
                  arities=dict(sorted(domain.arities.items())), binary_refinements=domain.binary_refinements,
                  released_splits=released, released_split=released[-1] if released else None,
                  omitted_split=hex(domain.omitted_split) if domain.omitted_split is not None else None,
                  omit_release=omit_release, retained_split_masks=retained, forbidden_split_masks=forbidden,
                  split_site=split_site, branch=branch, split_mask=hex(domain.split_mask) if domain.split_mask else None,
                  cutoff=cutoff, pruning_mode=prune, coherent_owner=hex(coherent_owner) if coherent_owner else None,
                  globally_forced_splits_assumed=0, input_dag_span_min=basis.source_total,
                  join_cap=join_cap, row_cap=row_cap, production_cap=production_cap, probe_cap=probe_cap,
                  chunk_size=chunk_size, cache_rows=cache_rows, coherent_complement=coherent_complement,
                  coherent_join_cap=coherent_join_cap, coherent_row_cap=coherent_row_cap,
                  coherent_probe_cap=coherent_probe_cap, possible_subset_cells=possible_cells,
                  possible_binary_productions=possible_productions,
                  dominance_limit=dominance, source=basis.source, source_splits_sha256=basis.proposal_sha256,
                  source_receipt_sha256=basis.receipt_sha256, observations_sha256=basis.observations_sha256,
                  reference_sha256=basis.reference_sha256, domain_sha256=sha256(domain_pin).hexdigest())
    try:
        roots = chart.eval(basis.full)
        minimum = chart.price_root(roots)
        if cutoff is None:
            result.update(status='exact_in_scaffold' if minimum is not None else 'empty_scaffold', exact_total=minimum)
        elif minimum is None or minimum > cutoff:
            result.update(status='target_excluded', conditional_lower=cutoff + 1)
        else:
            result.update(status='target_feasible', exact_total=minimum)
        result['root_profiles'] = len(roots)
    except (ChartCap, PruningCap) as limit:
        result.update(status=str(limit), open_region_leaves=chart.current_region, open_region_arity=chart.current_pieces,
                      open_region_mask=hex(chart.current_cover), open_cell_arity=chart.used_subset,
                      open_cell_child_mask=hex(chart.current_subset),
                      open_cell_productions=chart.current_cell_productions,
                      open_cell_possible_productions=(1 << (chart.used_subset - 1)) - 1)
    result.update(numeric_joins=chart.joins, completed_cells=chart.cells, new_profile_rows=chart.created_rows,
                  max_frontier=chart.frontier_max, equal_or_dearer=chart.equal_or_dearer,
                  dominance_checks=chart.dominance_checks, dominated=chart.dominated,
                  forbidden_cells=chart.forbidden_cells,
                  subset_visits=chart.subset_visits, production_visits=chart.production_visits,
                  empty_productions=chart.empty_productions, excluded_regions=chart.excluded_regions,
                  elapsed_seconds=time.monotonic() - start)
    if chart.pruner:
        result.update(pruning=chart.pruner.metrics(), outside=chart.outside.stats())
    if chart.coherent:
        result.update(coherent_outside=chart.coherent.stats(), coherent_gate=chart.coherent_gate.metrics())
    if chart.reuse is not None:
        result['frontier_reuse'] = chart.reuse.stats()
    return result


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('evidence_dir', type=Path)
    parser.add_argument('--replay-dir', type=Path)
    parser.add_argument('scaffold', choices=('selected', 'consensus'))
    parser.add_argument('--join-cap', type=int, default=1_000_000)
    parser.add_argument('--row-cap', type=int, default=50_000)
    parser.add_argument('--production-cap', type=int, default=3_000_000,
                        help='bound the combined visits to subset cells and binary productions')
    parser.add_argument('--dominance', type=int, default=0)
    parser.add_argument('--retain-extra', type=int, default=0)
    parser.add_argument('--cutoff', type=int)
    parser.add_argument('--prune', choices=('none', 'cost', 'demand', 'group'), default='none')
    parser.add_argument('--chunk-size', type=int, default=32)
    parser.add_argument('--probe-cap', type=int)
    parser.add_argument('--cache-rows', type=int, default=65_536,
                        help='bound cached sibling index rows per region, zero disables reuse')
    parser.add_argument('--split-site', type=int)
    parser.add_argument('--branch', choices=('present', 'omitted'))
    parser.add_argument('--release-mask', dest='release_masks', type=lambda text: int(text, 0),
                        action='append', default=[], help='release a retained named-leaf split, repeat in order')
    parser.add_argument('--omit-release', action='store_true',
                        help='require omission of only the final release, leaving earlier releases free')
    parser.add_argument('--coherent-owner', type=lambda text: int(text, 0),
                        help='price one connector against coherent exterior responses')
    parser.add_argument('--coherent-complement', type=int, default=3,
                        help='maximum omitted child groups for a coherent pricing query')
    parser.add_argument('--coherent-join-cap', type=int, default=300_000)
    parser.add_argument('--coherent-row-cap', type=int, default=30_000)
    parser.add_argument('--coherent-probe-cap', type=int, default=1_000_000)
    parser.add_argument('--label', default='')
    settings = vars(parser.parse_args())
    work = settings.pop('evidence_dir').resolve()
    label = settings.pop('label')
    start = time.monotonic()
    try:
        basis = load_refinement_input(work, settings.pop('replay_dir'))
        intake = time.monotonic() - start
        result = run_refinement(basis, **settings)
    except ValueError as invalid:
        parser.error(str(invalid))
    result['intake_seconds'] = intake
    result['elapsed_seconds'] += intake
    text = json.dumps(result, indent=2) + '\n'
    (work / f'refinement-{settings["scaffold"]}{label}.json').write_text(text)
    print(text, end='')


if __name__ == '__main__':
    main()
