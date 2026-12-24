"""Audit unpaid histories, price changes, retirements and actual joint purchases."""
import argparse
from collections import Counter
import csv
import hashlib
from pathlib import Path

import b29_reply_verify as prior
from b29_reply_verify import emit, key_table, must_reject, record, rows
from b30_reply_verify import panels, transition
from b32_reply_costs import METHODS, group, method_checks, report
from b32_reply_fixture import fixture
from b32_reply_inputs import branch_checks
from b32_reply_physical import PHYSICAL
from b32_reply_quote import effects, quote, solve, WITNESS
import b32_reply_shape as shape


CHARTS = ('B31', 'B32')
RAW = ('build', 'flow', 'work', 'menus', 'transfer', 'methods')
FIELDS = ('already_zero already_one retired_zero retired_one retired_tied retired_balanced '
          'stable thinned cells changed_contacts changed_prices different_table different_ties '
          'different_leads same_paid stale stale_ties untied gained_tie gained_balanced '
          'gained_reserved gained_second lost_tie strict rectangle negative comparisons scans').split()


def physical(source, work, rights, total, active, board, terms):
    path = work/'reply-physical.tsv'
    r, = rows(path)
    fields = [r['stage'], *(int(r[k]) for k in PHYSICAL[1:])]
    n = len({name for q in board.values() for name in (*q.lower, *q.upper)})
    incidences = sum(len(q.lower)+len(q.upper) for q in board.values())
    assert fields == ['joint', record(source/'full/batches.tsv')['live_states'], active,
                      len(rights), len(board), n, incidences, terms, total]
    assert fields[-2] >= incidences
    emit(path, PHYSICAL, [fields], True)


def verify(work, chart, old, source, samples, examples):
    fresh = chart == 'B32'
    output = work/chart
    flow, grants, offers, counts, basket, buys = branch_checks(old, source, output, fresh)
    ties = panels(output/'ties.tsv', True)
    paths = panels(output/'decisions.tsv', True)
    menus = panels(output/'menus.tsv')
    prices = panels(output/'prices.tsv')
    changes = panels(output/'transfer.tsv')
    bills = key_table(output/'methods.tsv', 'stage', 'method')
    native = prior.archived(source/'roles', True)
    index = record(source/'roles/index.tsv')
    uses = Counter(r['from'] for r in flow)
    parents = {}
    mids = sorted(offers, key=lambda x: int(x, 16))
    it = rows(output/'vectors.tsv')
    audit, screened = [], []
    actual = 0
    for entry in [{'stage': 'start', 'from': None}, *flow]:
        stage, source_stage = entry['stage'], entry['from']
        key = stage, 'unpaid'
        menu = menus.pop(key)
        price = prices.pop(key)
        rights = grants[stage]
        active = prior.live_offers(offers, rights, menu)
        lead, actions = ties.pop(key, []), paths.pop(key, [])
        archived = None if source_stage else native
        snapshot, crosses = prior.decisions('unpaid', menu, lead, actions, active, None, archived)
        if not source_stage:
            assert crosses == index['tied_crosses'] and len(lead) == index['selected_ties']
            assert menu['paths'] == index['paths']
            first = None
        else:
            previous, first, available = parents[source_stage]
            change = changes.pop(key)
            transition(previous, snapshot, change, menu, price)
        board, purchases = solve(stage, it, active, mids, lead, actions, first, menu)
        actual += len(board)
        carried = available if source_stage else (offers, offers)
        kept, screening = shape.check_stage(chart, stage, active, carried, rights, board, snapshot.admitted,
                                            purchases, samples)
        screened.append([chart, stage, group(stage) if source_stage else 'start', *screening])
        if stage == 'start':
            assert purchases == basket.pop('joint')
            if fresh:
                assert purchases[:1] == basket.pop('one')
        if fresh and stage == 'joint':
            assert purchases == basket.pop('follow', [])
            physical(source, work, rights, *counts[stage], board, price['terms'])
        if source_stage:
            data = effects(first, board, rights, offers, snapshot.admitted, change, chart, stage, examples)
            invoices = {name: bills.pop((stage, name)) for name in METHODS}
            method_checks(invoices, menu, price, change, data)
            if stage == 'joint':
                bad = dict(invoices, guard=dict(invoices['guard'], held=1+len(board)))
                must_reject(method_checks, bad, menu, price, change, data)
                must_reject(prior.live_offers, offers, set(), menu)
            audit.append([chart, stage, source_stage, group(stage), len(first), len(board),
                          *(data[k] for k in FIELDS)])
            uses[source_stage] -= 1
            if uses[source_stage] == 0:
                del parents[source_stage]
        if uses[stage]:
            parents[stage] = (snapshot, board, kept)
    assert next(it, None) is None
    assert not any((parents, ties, paths, menus, prices, changes, bills, basket))
    print(chart, len(flow), 'transitions,', actual, 'active menus repriced independently,',
          len(buys), 'real purchase batches verified', flush=True)
    return audit, [[chart, *r] for r in buys], screened


def datafiles(inputs, work):
    yield 'protocol', work/'protocol.txt'
    for chart, source in inputs.items():
        names = ['full/batches']
        if chart != 'B30':
            names.extend(('claims', 'packets', 'draws', 'full/restricted', 'counts', 'roles/buys',
                          'roles/prices', 'roles/trials', 'roles/index', 'roles/counts'))
        for name in names:
            yield chart+'/'+name, source/(name+'.tsv')
    prior_output = inputs['B31'].parent/'replies/B31'
    for name in ('flow', 'transfer', 'prices', 'menus', 'ties', 'decisions', 'work', 'build'):
        yield 'old/'+name, prior_output/(name+'.tsv')
    for chart in CHARTS:
        for name in (*RAW, 'vectors', 'ties', 'decisions', 'prices', 'basket'):
            yield chart+'/replies/'+name, work/chart/(name+'.tsv')


def sources(inputs, work):
    for name, path in datafiles(inputs, work):
        with path.open('rb') as f:
            yield name, path.stat().st_size, hashlib.file_digest(f, 'sha256').hexdigest()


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
    inputs = {'B30': root/'larch3-A30-B30.H0IyfLus/enrichment',
              'B31': root/'larch3-A31-B31.hrSfmI5A/enrichment', 'B32': work.parent/'enrichment'}
    fixture(work, check, quote)
    shape.fixtures(work, check)
    transitions, payments, comparisons, examples = [], [], [], []
    samples = None if check else []
    for chart, old in zip(CHARTS, ('B30', 'B31'), strict=True):
        effects, purchases, screens = verify(work, chart, inputs[old], inputs[chart], samples, examples)
        transitions.extend(effects)
        payments.extend(purchases)
        comparisons.extend(screens)
    shape.clocks(work, check, samples, comparisons)
    examples.sort(key=lambda r: (r[0], r[1], int(r[2], 16), r[3]))
    emit(work/'reply-witness.tsv', WITNESS, examples, check)
    emit(work/'reply-shape.tsv', ['chart', 'stage', 'group', *shape.FIELDS], comparisons, check)
    emit(work/'reply-status.tsv', 'chart stage from group before active'.split()+FIELDS, transitions, check)
    emit(work/'reply-purchases.tsv',
         'chart stage decisions rights isolated interactions gain'.split(), payments, check)
    report(work, CHARTS, check)
    for name in RAW:
        results = []
        for chart in CHARTS:
            for r in rows(work/chart/(name+'.tsv')):
                if name == 'work':
                    r['products'] = sum(int(r[k]) for k in ('inside', 'seeds', 'outside'))
                    r['reads'] = int(r['read_up']) + int(r['read_down'])
                if not results:
                    labels = list(r)
                assert labels == list(r)
                results.append([chart, *r.values()])
        emit(work/('reply-'+name+'.tsv'), ['chart', *labels], results, check)
    emit(work/'reply-sources.tsv', 'source bytes sha256'.split(), sources(inputs, work), check)


if __name__ == '__main__':
    main()
