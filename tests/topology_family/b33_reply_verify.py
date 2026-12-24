"""Reconstruct B33 stages and prices, then reconcile the native charges."""
import argparse
from collections import Counter
import csv
import gzip
import hashlib
from pathlib import Path

import b29_reply_verify as prior
from b29_reply_verify import emit, key_table, must_reject, record, rows
from b30_reply_verify import panels, transition
from b32_reply_fixture import fixture
from b32_reply_quote import effects, quote, solve, WITNESS
from b32_reply_verify import FIELDS, physical
import b32_reply_shape as shape
import b33_reply_books as books
from b33_reply_costs import group, report, summary
from b33_reply_inputs import acquisition, branch_checks
from b33_reply_physical import vectors


RAW = ('build', 'flow', 'work', 'menus', 'transfer', 'methods', 'routes', 'controls')


def controls(work, check):
    output = work/'B33'
    fixture(work, check, quote)
    shape.fixtures(work, check)
    assert (output/'matrix.tsv').read_bytes() == (work/'reply-degree.tsv').read_bytes()
    blockers = list(rows(work/'reply-conflict.tsv'))
    dormant = list(rows(work/'reply-obstruction.tsv'))
    expected = []
    for i, r in enumerate(blockers):
        buys = int(r['purchases'])
        kept = int(r['retained'])
        expected.append([6, i, 2, kept, 1, kept-1, kept, i, 0, buys, buys*int(r['quote'])])
    for i, r in enumerate(dormant):
        expected.append([7, i, 1, 1, 1, 0, 1, i, 0, int(r['best']) > 0, int(r['gain'])])
    assert [list(map(int, row.values())) for row in rows(output/'controls.tsv')] == expected


def purchases(entries, stage, expected, mids):
    for middle, *item in expected:
        v = next(entries)
        assert v['stage'] == stage and mids[int(v['market'])] == middle == v['middle']
        assert item == [int(v[k]) for k in ('l0', 'u0', 'l1', 'u1', 'quote')]


def verify(work, source, plan):
    output = work/'B33'
    flow, grants, offers, counts, basket, buys = plan
    ties = panels(output/'ties.tsv', True)
    paths = panels(output/'decisions.tsv', True)
    menus = panels(output/'menus.tsv')
    prices = panels(output/'prices.tsv')
    changes = panels(output/'transfer.tsv')
    bills = key_table(output/'methods.tsv', 'stage', 'method')
    routes = key_table(output/'routes.tsv', 'stage', 'method')
    kept = rows(output/'kept.tsv')
    choices = rows(output/'choices.tsv')
    receipts = rows(output/'basket.tsv')
    native = prior.archived(source/'roles', True)
    index = record(source/'roles/index.tsv')
    uses = Counter(r['from'] for r in flow)
    parents = {}
    mids = sorted(offers, key=lambda x: int(x, 16))
    links = books.shared(offers)
    it = vectors(output)
    audit, screened, examples = [], [], []
    actual = paid = 0
    seed = offers
    for entry in [{'stage': 'start', 'from': None, 'edges': 0}, *flow]:
        stage, source_stage = entry['stage'], entry['from']
        key = stage, 'unpaid'
        menu = menus.pop(key)
        price = prices.pop(key)
        rights = grants[stage]
        active = prior.live_offers(offers, rights, menu)
        lead, actions = ties.pop(key, []), paths.pop(key, [])
        archived = None if source_stage else native
        snapshot, crosses = prior.decisions('unpaid', menu, lead, actions, active, None, archived)
        if source_stage:
            previous, inherited = parents[source_stage]
            change = changes.pop(key)
            transition(previous, snapshot, change, menu, price)
            before = inherited[0]
        else:
            assert crosses == index['tied_crosses'] and len(lead) == index['selected_ties']
            assert menu['paths'] == index['paths']
            inherited = before = None
        board, selected = solve(stage, it, active, mids, lead, actions, before, menu)
        actual += len(board)
        paid += len(selected)
        purchases(choices, stage, selected, mids)
        effect = None
        if source_stage:
            effect = effects(before, board, rights, offers, snapshot.admitted, change, 'B33', stage, examples)
            audit.append(['B33', stage, source_stage, group(stage), len(before), len(board),
                          *(effect[k] for k in FIELDS)])
        reduced, evidence = books.verify(stage, int(entry['edges']), offers, links, rights, active,
                                         board, snapshot.admitted, selected, inherited, seed, next(kept),
                                         routes, bills, price, mids, effect)
        screened.append(['B33', stage, group(stage), *evidence])
        if stage == 'start':
            # A property of these d10 observations, not a screening hypothesis.
            assert all(len(q.paid[0]) == 1 for q in board.values())
            seed = reduced
            assert selected == basket.pop('joint') and selected[:1] == basket.pop('one')
            purchases(receipts, 'one', selected[:1], mids)
            purchases(receipts, 'joint', selected, mids)
        if stage == 'joint':
            assert selected == basket.pop('follow', [])
            purchases(receipts, 'follow', selected, mids)
            physical(source, work, rights, *counts[stage], board, price['terms'])
            must_reject(prior.live_offers, offers, set(), menu)
        if source_stage:
            uses[source_stage] -= 1
            if uses[source_stage] == 0:
                del parents[source_stage]
        if uses[stage]:
            parents[stage] = (snapshot, (board, active, reduced))
    assert all(next(stream, None) is None for stream in (it, kept, choices, receipts))
    assert not any((parents, ties, paths, menus, prices, changes, bills, basket, routes))
    print('B33', len(flow), 'transitions,', actual, 'active menus repriced independently,',
          paid, 'ordered purchases verified,', len(buys), 'actual batches', flush=True)
    return audit, [['B33', *r] for r in buys], screened, examples


def files(old, source, work):
    yield 'protocol', work/'protocol.txt'
    yield 'B32/full/batches', old/'full/batches.tsv'
    for name in ('full/batches', 'claims', 'packets', 'draws', 'full/restricted', 'counts', 'roles/buys',
                 'roles/prices', 'roles/trials', 'roles/index', 'roles/counts'):
        yield 'B33/'+name, source/(name+'.tsv')
    for name in (*RAW, 'ties', 'decisions', 'prices', 'basket', 'choices', 'kept', 'matrix'):
        yield 'B33/replies/'+name, work/'B33'/(name+'.tsv')


def sources(old, source, work):
    for name, path in files(old, source, work):
        with path.open('rb') as f:
            yield name, path.stat().st_size, hashlib.file_digest(f, 'sha256').hexdigest()
    # The gzip version and block choices are irrelevant to the vector stream.
    length, digest = 0, hashlib.sha256()
    with gzip.open(work/'B33/vectors.tsv.gz', 'rb') as f:
        while chunk := f.read(2**20):
            length += len(chunk)
            digest.update(chunk)
    yield 'B33/replies/vectors', length, digest.hexdigest()


def tables(work, check, evidence):
    transitions, payments, comparisons, examples = evidence
    examples.sort(key=lambda r: (r[0], r[1], int(r[2], 16), r[3]))
    emit(work/'reply-witness.tsv', WITNESS, examples, check)
    emit(work/'reply-shape.tsv', ['chart', 'stage', 'group', *books.SHAPE], comparisons, check)
    emit(work/'reply-status.tsv', 'chart stage from group before active'.split()+FIELDS, transitions, check)
    emit(work/'reply-purchases.tsv', 'chart stage decisions rights isolated interactions gain'.split(),
         payments, check)
    summary(work, check)
    report(work, check)
    for name in RAW:
        results = []
        for r in rows(work/'B33'/(name+'.tsv')):
            if name == 'work':
                r['products'] = sum(int(r[k]) for k in ('inside', 'seeds', 'outside'))
                r['reads'] = int(r['read_up']) + int(r['read_down'])
            if not results:
                labels = list(r)
            assert labels == list(r)
            results.append(['B33', *r.values()])
        emit(work/('reply-'+name+'.tsv'), ['chart', *labels], results, check)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--check', action='store_true')
    parser.add_argument('work', type=Path)
    parser.add_argument('root', type=Path)
    args = parser.parse_args()
    if not __debug__:
        raise RuntimeError('checking requires Python assertions')
    work, root, check = args.work, args.root, args.check
    csv.field_size_limit(2**22)
    old = root/'larch3-A32-B32.KvjqtxmH/enrichment'
    source = work.parent/'enrichment'
    controls(work, check)
    plan = branch_checks(old, source, work/'B33')
    tables(work, check, verify(work, source, plan))
    acquisition(source, plan[0])
    emit(work/'reply-sources.tsv', 'source bytes sha256'.split(), sources(old, source, work), check)


if __name__ == '__main__':
    main()
