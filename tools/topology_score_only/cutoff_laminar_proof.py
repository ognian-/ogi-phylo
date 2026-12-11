"""Compare pairwise and joint connector checks at a replayed exact cutoff."""

import argparse
from collections import Counter, defaultdict
from dataclasses import dataclass
from itertools import combinations
import json
from pathlib import Path

from connector_signatures import floor_networks
from cutoff_hybrid_proof import load_selected_proofs, pin, prove_selected_cutoffs, scopes
from forced_block_bounds import ReplayLimit, Work
from laminar_cutoff_join import Case, Family, join_families
from laminar_network_scope import possible as simultaneous_cuts
from signature_case_proof import Network
from split_proof import conflict


@dataclass(frozen=True)
class GraphCase:
    index: int
    cuts: tuple
    network: Network
    width: int
    floor: int


def tight_blocks(ledgers, target, pivot=None, present=None):
    """Use unconditional block floors that an exact packing pins at this cutoff."""
    blocks = defaultdict(set)
    for ledger in ledgers:
        if ledger.exact != target:
            continue
        for term in ledger.terms:
            if not term.weight:
                continue
            if term.kind == 'disjunction':
                if term.split != pivot:
                    continue
                # One component spends the entire normalized increment.
                slot, _ = term.pieces[1 - int(present)]
            else:
                slot, _ = term.pieces[0]
            blocks[slot].add(term.name)
    return {slot: sorted(terms) for slot, terms in sorted(blocks.items())}


def prepare(groups, slots, catalog_limit, work):
    catalogues = {}
    stats = []
    for slot in slots:
        block = groups.blocks[slot]
        width = len(block.coordinates)
        row = dict(block=slot, width=width, floor=block.lower, distinct=len(block.projected),
                   coordinates=list(block.coordinates))
        stats.append(row)
        if width > 32:
            row.update(status='width_cap', graphs=0)
            continue
        if not work.left:
            row.update(status='work_cap', graphs=0)
            continue
        limit = min(catalog_limit, work.left)
        local = Work(limit)
        catalog = floor_networks(block.projected, width, block.lower, local, vertex_limit=35_000,
                                 unseen_limit=8)
        graphs = []
        status = catalog.reason
        if catalog.complete:
            try:
                for index, connectors in enumerate(catalog.configurations):
                    local.take(3 * width * (len(block.projected) + len(connectors)))
                    network = Network(block.projected, connectors, width, groups.basis.universe)
                    cuts = network.bridges(local)
                    if cuts is None:
                        raise ValueError('disconnected complete connector case')
                    cuts = tuple(sorted(cut for cut in cuts if 1 < cut.bit_count() < groups.basis.full.bit_count()))
                    graphs.append(GraphCase(index, cuts, network, width, block.lower))
            except ReplayLimit:
                status = 'signature_work_cap'
        work.take(limit - local.left)
        if status == 'complete':
            catalogues[slot] = tuple(graphs)
        row.update(status=status, catalog=catalog.catalog, prefixes=catalog.prefixes, graphs=len(graphs),
                   signatures=len({graph.cuts for graph in graphs}), work=limit - local.left)
    return catalogues, stats


class CutChecks:
    def __init__(self):
        self.cache = {}

    def admits(self, graph, required, work):
        for cut in required:
            work.take()
            key = graph.network, cut
            if key not in self.cache:
                self.cache[key] = graph.network.cut_possible(cut, work)
            if not self.cache[key]:
                return False
        return True


def prepare_scope(catalogues, slots, required, forbidden, work, checks):
    selected, ruled_out = {}, {}
    for slot in slots:
        if slot not in catalogues:
            continue
        retained, counts = [], Counter()
        for graph in catalogues[slot]:
            work.take(1 + len(graph.cuts) * (1 + len(required)))
            if any(cut in forbidden for cut in graph.cuts):
                counts['forbidden_bridge'] += 1
            elif any(conflict(cut, fixed) for cut in graph.cuts for fixed in required):
                counts['crossing_bridge'] += 1
            elif not checks.admits(graph, required, work):
                counts['unavailable_required_cut'] += 1
            else:
                retained.append(graph)
        selected[slot] = retained
        if counts:
            ruled_out[str(slot)] = dict(counts)
    return selected, ruled_out


def compare_pairs(graphs, checks, work):
    compared = attempts = 0
    for left, right in combinations(graphs, 2):
        compared += 1
        for a in graphs[left]:
            for b in graphs[right]:
                attempts += 1
                work.take(1 + len(a.cuts) * len(b.cuts))
                if (all(not conflict(cut, other) for cut in a.cuts for other in b.cuts)
                        and checks.admits(a, b.cuts, work) and checks.admits(b, a.cuts, work)):
                    break
            else:
                continue
            break
        else:
            return dict(excluded=True, complete=True, status='pair_excluded', pairs=compared,
                        combinations=attempts, decisive_blocks=[left, right])
    return dict(excluded=False, complete=True, status='all_pairs_open', pairs=compared, combinations=attempts)


def compare_spanning(graphs, required, forbidden, work):
    from laminar_span_trees import spanning_tree_cuts

    checked = []
    limited = False
    for slot, cases in graphs.items():
        excluded = 0
        for graph in cases:
            network = graph.network
            if len(network.genomes) > 16:
                limited = True
                break
            named_rows = tuple(zip(network.genomes, network.groups))
            projected = {genome: names for genome, names in named_rows if names}
            connectors = tuple(genome for genome, names in named_rows if not names)
            result = spanning_tree_cuts(projected, connectors, graph.width, network.universe, required,
                                        forbidden, work, trial_limit=50_000, checked_floor=graph.floor)
            checked.append(dict(block=slot, graph=graph.index, status=result.status,
                                trees=result.spanning_trees, edge_subsets=result.edge_subsets, work=result.work,
                                rejected_required=result.rejected_required,
                                rejected_forbidden=result.rejected_forbidden))
            limited |= not result.complete
            if not (result.complete and result.excluded):
                break
            excluded += 1
        if excluded == len(cases):
            return dict(excluded=True, complete=True, status='spanning_excluded',
                        decisive_blocks=[slot], checked=checked)
    return dict(excluded=False, complete=not limited, status='spanning_open', checked=checked)


def compare(mode, catalogues, slots, required, forbidden, named, limit, state_cap):
    work = Work(limit)
    checks = CutChecks()
    retained, ruled_out = {}, {}
    queries = rejections = 0
    try:
        ordered_required = tuple(sorted(required, key=lambda mask: (-mask.bit_count(), mask)))
        retained, ruled_out = prepare_scope(catalogues, slots, ordered_required, forbidden, work, checks)
        empty = next((slot for slot, rows in retained.items() if not rows), None)
        if empty is not None:
            result = dict(excluded=True, complete=True, status='single_excluded', decisive_blocks=[empty])
        elif mode == 'pairwise':
            result = compare_pairs(retained, checks, work)
        elif mode == 'spanning':
            result = compare_spanning(retained, ordered_required, forbidden, work)
        else:
            families = [Family(slot, tuple(Case(graph.index, graph.cuts) for graph in rows))
                        for slot, rows in retained.items()]

            def check_scope(cuts, _banned, meter):
                nonlocal queries, rejections
                queries += 1
                for rows in retained.values():
                    # Scope-only necessary checks preserve subsumption even
                    # when the concrete case used to reach a scope changes.
                    if not any(simultaneous_cuts(graph.network, cuts, meter) for graph in rows):
                        rejections += 1
                        return False
                return True

            result = join_families(families, required, forbidden, named, work, state_cap=state_cap,
                                   check=check_scope if mode == 'joint_cells' else None)
    except ReplayLimit:
        result = dict(excluded=False, complete=False, status='work_cap')
    result.update(work=limit - work.left, scope_queries=queries, scope_rejections=rejections,
                  retained={str(slot): len(rows) for slot, rows in retained.items()}, ruled_out=ruled_out)
    return result


def experiment(prior, prior_path, catalog_work, catalog_limit, comparison_work, state_cap):
    from laminar_d10_budget import derive_block_two

    arguments = load_selected_proofs(*(Path(prior['inputs'][key]['path']) for key in ('frozen', 'archived', 'ranked')))
    incumbent, groups, ledgers, _ = arguments
    checked = prove_selected_cutoffs(*arguments, prior['limits'], prior)
    trial = checked['trials'][-1]
    target = trial['target']
    if trial['excluded'] or target != checked['lower'] or not any(ledger.exact == target for ledger in ledgers):
        raise ValueError('requires an open cutoff with an exact checked packing')
    required, forbidden = scopes(trial['stages'][-1]['result'])
    exchange = derive_block_two(groups, ledgers, target, forbidden)
    pivots = {term.split for ledger in ledgers if ledger.exact == target for term in ledger.terms
              if term.kind == 'disjunction' and term.split not in required and term.split not in forbidden
              and all(not conflict(term.split, cut) for cut in required)}
    pivot = min(pivots) if pivots else None
    layouts = [('all', required, forbidden, tight_blocks(ledgers, target))]
    if pivot:
        layouts += [('present', required | {pivot}, forbidden, tight_blocks(ledgers, target, pivot, True)),
                    ('omitted', required, forbidden | {pivot}, tight_blocks(ledgers, target, pivot, False))]
    if exchange is not None:
        layouts.append(('exchange', required, forbidden, {exchange['block']: ['checked_exchange']}))
    flat = sorted(set().union(*(slots for _, _, _, slots in layouts)),
                  key=lambda slot: (groups.blocks[slot].lower - len(groups.blocks[slot].projected), slot))
    catalogues, preparation = prepare(groups, flat, catalog_limit, Work(catalog_work))
    print('catalogues', len(catalogues), 'of', len(flat), flush=True)
    modes = ('pairwise', 'joint_bridges', 'joint_cells', 'spanning')
    branches = {}
    for label, fixed, banned, slots in layouts:
        result = {mode: compare(mode, catalogues, slots, fixed, banned, incumbent.full, comparison_work, state_cap)
                  for mode in modes}
        branches[label] = dict(required=list(map(hex, sorted(fixed))), forbidden=list(map(hex, sorted(banned))),
                               tight_terms={str(slot): terms for slot, terms in slots.items()}, methods=result)
        print(label, *((mode, result[mode]['status'], result[mode]['work']) for mode in modes), flush=True)

    # Continue measuring common-topology checks after taking out the direct
    # one-block wins. All remaining block budgets are still necessary.
    input_rows = branches['all']
    unary = input_rows['methods']['pairwise']['retained']
    survivors = {int(slot): terms for slot, terms in input_rows['tight_terms'].items() if unary.get(slot)}
    result = {mode: compare(mode, catalogues, survivors, required, forbidden, incumbent.full,
                            comparison_work, state_cap) for mode in modes}
    branches['survivors'] = dict(required=input_rows['required'], forbidden=input_rows['forbidden'],
                                 tight_terms={str(slot): terms for slot, terms in survivors.items()}, methods=result)
    print('survivors', *((mode, result[mode]['status'], result[mode]['work']) for mode in modes), flush=True)

    def excluded(label):
        return label in branches and any(row['excluded'] for row in branches[label]['methods'].values())

    lower = target + int(excluded('all') or excluded('exchange') or excluded('survivors')
                         or (excluded('present') and excluded('omitted')))
    return dict(kind='laminar_connector_cutoff_v1', prior=pin(prior_path), cutoff=target, upper=incumbent.upper,
                lower=lower, pivot=hex(pivot) if pivot else None, preparation=preparation, branches=branches,
                exchange=exchange, limits=dict(catalog_work=catalog_work, catalog_limit=catalog_limit,
                                               comparison_work=comparison_work, state_cap=state_cap))


def main():
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument('prior', type=Path, help='replayable exact hybrid cutoff receipt')
    cli.add_argument('output', type=Path)
    cli.add_argument('--catalog-work', type=int, default=30_000_000)
    cli.add_argument('--catalog-limit', type=int, default=8_000_000)
    cli.add_argument('--comparison-work', type=int, default=4_292_260)
    cli.add_argument('--state-cap', type=int, default=10_000)
    cli.add_argument('--verify', type=Path, help='cold-replay and match the complete experiment receipt')
    args = cli.parse_args()
    limits = {name: getattr(args, name) for name in ('catalog_work', 'catalog_limit', 'comparison_work', 'state_cap')}
    if min(limits.values()) < 1:
        cli.error('work and state limits must be positive')
    prior = json.loads(args.prior.read_bytes())
    result = experiment(prior, args.prior, **limits)
    if args.verify and json.loads(json.dumps(result)) != json.loads(args.verify.read_bytes()):
        raise ValueError('cold laminar cutoff replay differs')
    args.output.write_text(json.dumps(result, indent=2) + '\n')
    print('unrestricted interval', result['lower'], result['upper'])


if __name__ == '__main__':
    main()
