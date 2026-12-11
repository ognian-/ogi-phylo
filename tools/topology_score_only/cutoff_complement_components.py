#!/usr/bin/env python3
"""Strengthen a checked retained/complement topology bound using whole conflict components."""

import argparse
from collections import defaultdict
from hashlib import file_digest
from itertools import combinations, product
import json
from pathlib import Path
import resource
import sys
import time
from types import SimpleNamespace

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / 'tests' / 'topology_certify'))

from replay import ConflictCover, ReplayLimit, Work, by_domain, native, parse_tree, verify
from repl import bound, receipt


def pin(path):
    with path.open('rb') as stream:
        checksum = file_digest(stream, 'sha256').hexdigest()
    return dict(path=str(path.resolve()), bytes=path.stat().st_size, sha256=checksum)


def components(conflicts, work):
    pending = (1 << len(conflicts)) - 1
    while pending:
        first = pending & -pending
        remaining = first
        pending ^= first
        vertices = []
        while remaining:
            work.take()
            bit = remaining & -remaining
            remaining ^= bit
            index = bit.bit_length() - 1
            vertices.append(index)
            unseen = pending & conflicts[index]
            pending ^= unseen
            remaining |= unseen
        yield vertices


def component_cover(graph, vertices, work):
    edges = [(i, j) for i, j in combinations(vertices, 2) if graph.conflicts[i] >> j & 1]
    best = sum(graph.weight[i] for i in vertices)
    for subset in range(1 << len(vertices)):
        work.take(len(vertices) + len(edges) + 1)
        selection = {index for offset, index in enumerate(vertices) if subset >> offset & 1}
        if all(i in selection or j in selection for i, j in edges):
            best = min(best, sum(graph.weight[i] for i in selection))
    return best


def observed_genotypes(columns, work):
    """Retain the original pairing of allele groups through shared named leaves."""
    regions = list(enumerate(columns[0]))
    for coordinate, column in enumerate(columns[1:], 1):
        work.take(len(regions) * len(column))
        regions = [(genome | allele << (2 * coordinate), tips & other)
                   for (genome, tips), (allele, other) in product(regions, enumerate(column))
                   if tips & other]
    return sorted(genome for genome, _ in regions)


def one_connector_floor(genotypes, width, work):
    """Check whether the observed unit-edge graph needs zero, one, or at least two extra vertices."""
    observed = set(genotypes)
    pending = set(observed)
    shells = []
    while pending:
        stack = [pending.pop()]
        shell = set()
        while stack:
            genome = stack.pop()
            for position in range(width):
                for change in (1, 2, 3):
                    work.take()
                    neighbor = genome ^ (change << (2 * position))
                    if neighbor in pending:
                        pending.remove(neighbor)
                        stack.append(neighbor)
                    elif neighbor not in observed:
                        shell.add(neighbor)
        shells.append(shell)
    if len(shells) == 1:
        return len(observed) - 1, 1, None
    shared = len(set.intersection(*shells))
    return len(observed) + (shared == 0), len(shells), shared


def complement_ledger(rows, columns):
    retained, = by_domain(rows, 'connector', 'retained')
    complement, = by_domain(rows, 'mixed', 'complement')
    rounds = by_domain(rows, 'round', 'complement')
    if not retained['available'] or not complement['available'] or not rounds:
        return None
    initial = rounds[0]
    if initial['round'] or initial['required'] or initial['block_floor'] or by_domain(rows, 'block', 'complement'):
        return None
    sites = {row['site'] for row in by_domain(rows, 'site', 'complement')}
    active = {site: columns[site] for site in sites if site in columns}
    singleton_floor = sum(len(partition) - 1 for partition in active.values())
    if initial['residual_floor'] != singleton_floor:
        raise ValueError('zero-cut complement singleton floor differs from the checked observations')
    # The independent replay established the round-zero debit. Subsequent
    # conditional rounds supply no payment in this calculation.
    return retained, sites, active, singleton_floor, initial['cover_floor']


def refine(ledger, limits):
    retained, sites, active, singleton_floor, old_cover = ledger
    start = time.monotonic()
    work = Work(limits.component_work)
    graph = ConflictCover(active, work, limits.cover_groups)
    site_groups = defaultdict(list)
    for site, partition in active.items():
        work.take()
        site_groups[graph.idx[partition]].append(site)
    records = []
    component_count = 0
    for vertices in components(graph.conflicts, work):
        component_count += 1
        component_sites = sorted(site for index in vertices for site in site_groups[index])
        if not 2 <= len(component_sites) <= limits.width:
            continue
        debit = component_cover(graph, vertices, work)
        baseline = debit + sum(len(active[site]) - 1 for site in component_sites)
        genotypes = observed_genotypes([active[site] for site in component_sites], work)
        floor, groups, connectors = one_connector_floor(genotypes, len(component_sites), work)
        records.append(dict(sites=component_sites, projected_genotypes=genotypes, local_cover=debit,
                            baseline=baseline, connector_floor=floor, hamming_components=groups,
                            shared_one_step_connectors=connectors, surplus=max(0, floor - baseline)))
    component_work = limits.component_work - work.left
    component_seconds = time.monotonic() - start
    start = time.monotonic()
    graph.work = work = Work(limits.cover_work)
    try:
        exact_cover = graph.minimum(graph.weight)
    except ReplayLimit:
        exact_cover = None
    if exact_cover is not None and exact_cover < old_cover:
        raise ValueError('completed conflict cover is weaker than its independently checked bound')
    cover_lower = old_cover if exact_cover is None else exact_cover
    # The weighted cover separates exactly by whole conflict components.
    # Replace each paid local minimum once using its disjoint original columns.
    surplus = sum(row['surplus'] for row in records)
    complement_lower = singleton_floor + cover_lower + surplus
    return dict(retained_lower=retained['lower'], retained_genotypes=retained['genomes'],
                retained_connector_debit=retained['packed'], complement_sites=len(sites),
                complement_active_sites=len(active), complement_singleton_floor=singleton_floor,
                complement_cover_lower=cover_lower, complement_prior_cover=old_cover,
                complement_lower=complement_lower, lower=retained['lower'] + complement_lower,
                component_surplus=surplus, upgraded_components=sum(row['surplus'] > 0 for row in records),
                conflict_vertices=len(graph.states), conflict_edges=sum(mask.bit_count() for mask in graph.conflicts) // 2,
                conflict_components=component_count, projections=records,
                component_work=component_work, component_seconds=component_seconds,
                cover_work=limits.cover_work - work.left, cover_seconds=time.monotonic()-start,
                cover_status='exact' if exact_cover is not None else 'work_cap')


def evaluate(args, artifacts):
    start = time.monotonic()
    result = dict(kind='cutoff_complement_components_v1', inputs=artifacts, status='replay_open',
                  limits=dict(replay_work=args.replay_work, component_work=args.component_work,
                              cover_work=args.cover_work, cover_groups=args.cover_groups,
                              virtual_address_mib=args.as_mib, maximum_component_sites=args.width),
                  lower=None, upper=None)
    replay_args = SimpleNamespace(receipt=args.receipt, source=args.source, source_name=args.source_name,
                                  witness=None, observations=None, identity_parser=None, plan=None,
                                  work=args.replay_work, cover_groups=args.cover_groups)
    checked_lower, checked_upper, unresolved = verify(replay_args)
    result.update(replayed_lower=checked_lower, replayed_upper=checked_upper,
                  replay_seconds=time.monotonic()-start)
    if unresolved or checked_lower is None or checked_upper is None:
        result['reason'] = unresolved or ['independent replay did not establish both prior endpoints']
        return result
    result.update(lower=checked_lower, upper=checked_upper)
    header, rows = receipt(args.receipt.read_text(), args.source_name)
    if (header['incumbent'] != 'source' or header['scope'] != 'all_topologies' or
            header['scoring'] != 'unit_free_internal_fixed_reference_ua'):
        raise ValueError('expected a Source-only proof for the unrestricted unit-edge score')
    graph = native(args.source)
    selected = parse_tree(graph, rows['topology_certify_choice'], header['source_sha256'])
    if args.witness:
        witness = native(args.witness)
        literal = parse_tree(witness, literal=True)
        if (witness.reference != graph.reference or witness.reference_id != graph.reference_id or
                literal[0] != selected[0]):
            raise ValueError('literal witness observations or reference differ from the checked Source')
        result['literal_witness'] = dict(total=literal[3], actual_ua=literal[4])
        result['upper'] = min(checked_upper, literal[3])
    columns = bound['original_partitions'](selected[0], graph.reference.upper())
    ledger = complement_ledger(rows, columns)
    if ledger is None:
        result.update(status='inapplicable', reason='no eligible unconditional complement ledger')
        return result
    try:
        refinement = refine(ledger, args)
    except (MemoryError, ReplayLimit) as exc:
        result.update(status='component_open', reason=str(exc) or type(exc).__name__)
        return result
    lower = max(checked_lower, refinement['lower'])
    if lower > result['upper']:
        raise ValueError('refined lower exceeds the independently checked upper')
    result.update(status='verified', lower=lower, proof_advance=lower-checked_lower, refinement=refinement)
    return result


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('receipt', type=Path, help='sealed native Source-only topology_certify output')
    parser.add_argument('source', type=Path, help='native Source protobuf used by the receipt')
    parser.add_argument('output', type=Path, help='output JSON file')
    parser.add_argument('--witness', type=Path, help='optional literal native tree with matching observations')
    parser.add_argument('--source-name', default='S')
    parser.add_argument('--replay-work', type=int, default=1_000_000_000)
    parser.add_argument('--component-work', type=int, default=30_000_000)
    parser.add_argument('--cover-work', type=int, default=10_000_000)
    parser.add_argument('--cover-groups', type=int, default=8192)
    parser.add_argument('--as-mib', type=int, default=768)
    parser.add_argument('--width', type=int, default=6)
    args = parser.parse_args()
    if min(args.replay_work, args.component_work, args.cover_work, args.cover_groups, args.as_mib) < 1:
        parser.error('resource allowances must be positive')
    if not 2 <= args.width <= 16:
        parser.error('width must be between 2 and 16 original columns')
    paths = dict(receipt=args.receipt, source=args.source)
    if args.witness:
        paths['witness'] = args.witness
    if any(args.output.resolve() == path.resolve() for path in paths.values()):
        parser.error('output must differ from each proof input')
    current_limit, hard_limit = resource.getrlimit(resource.RLIMIT_AS)
    byte_limit = args.as_mib * 1024 * 1024
    if current_limit != resource.RLIM_INFINITY:
        byte_limit = min(byte_limit, current_limit)
    resource.setrlimit(resource.RLIMIT_AS, (byte_limit, hard_limit))
    start = time.monotonic()
    try:
        artifacts = {name: pin(path) for name, path in paths.items()}
        result = evaluate(args, artifacts)
        if any(artifacts[name] != pin(path) for name, path in paths.items()):
            raise ValueError('a proof input changed during replay')
    except (MemoryError, ReplayLimit) as exc:
        result = dict(kind='cutoff_complement_components_v1', status='replay_open', lower=None, upper=None,
                      reason=str(exc) or type(exc).__name__)
    except (AssertionError, LookupError, OSError, TypeError, ValueError) as exc:
        print(f'INVALID {exc}', file=sys.stderr)
        return 2
    rss = resource.getrusage(resource.RUSAGE_SELF).ru_maxrss
    result.update(elapsed_seconds=time.monotonic()-start, peak_rss_kib=rss // 1024 if sys.platform == 'darwin' else rss)
    args.output.write_text(json.dumps(result, indent=2)+'\n')
    print(f"{result['status']} checked_lower={result['lower']} checked_upper={result['upper']}")
    return 0 if result['status'] in ('verified', 'inapplicable') else 3


if __name__ == '__main__':
    sys.exit(main())
