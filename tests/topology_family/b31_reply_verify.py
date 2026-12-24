"""Reconcile both update histories and the locked full and incremental prices."""
import argparse
import csv
import hashlib
from collections import Counter, defaultdict
from pathlib import Path

import b29_reply_verify as prior
import b30_reply_verify as transfer
import b31_reply_endpoints as endpoints
from b29_reply_verify import emit, key_table, must_reject, record, rows
from b31_reply_costs import report
from b31_reply_fit import METHODS, PANELS, commitment, make_fit
from b31_reply_fixture import fixture


CHARTS = ('B30', 'B31')
AMBIGUOUS = ('ambiguous', 'heldout', 'dense')
TABLES = ('build', 'flow', 'work', 'menus', 'transfer', 'methods', 'invalid', 'routes')


def panels(path, many=False):
    data = defaultdict(list) if many else {}
    for r in ledger(path):
        key = r.pop('stage'), r.pop('panel')
        if many:
            data[key].append(r)
        else:
            assert key not in data
            if 'method' in r:
                assert r.pop('method') == 'full'
            data[key] = {k: int(v) for k, v in r.items()}
    return data


def ledger(path):
    for r in transfer.read(path):
        if r['stage'].startswith('dense.'):
            assert r['panel'] == 'ambiguous'
            r['stage'], r['panel'] = r['stage'][6:], 'dense'
        assert r['panel'] in PANELS
        yield r


def prefix_streams(path, test):
    starts = [int(r['first_probe']) for r in rows(path / 'draws.tsv')]
    streams = 4 if test else 1
    grants = [dict() for _ in range(streams)]
    doubles = [set() for _ in range(streams)]
    s = 0
    with (path / 'packets.tsv').open() as f:
        next(f)
        for line in f:
            _, probe, lo, hi, _ = line.split()
            probe, lo, hi = map(int, (probe, lo, hi))
            while probe >= starts[s+1] and s < streams:
                s += 1
            if s == streams:
                break
            if lo and hi and not doubles[s]:
                doubles[s] = {lo, hi}
            for x in lo, hi:
                if x and len(grants[s]) < 2048:
                    grants[s][x] = None
    for s, d in enumerate(doubles):
        assert len(d) == 2 and len(grants[s]) == 2048
        yield ('double'+str(s) if s else 'double'), (2, d)
        for n in ((1, 8, 64, 512) if test else (1, 4, 8, 16, 32, 64, 128, 512, 2048)):
            yield f'A{s}-{n}', (n, set(list(grants[s])[:n]))


def branch_checks(inputs, chart, output):
    test = chart == 'B31'
    path = inputs[chart]
    base = inputs['B30' if test else 'B29']
    initial = record(base / 'full/batches.tsv')
    final = record(path / 'full/batches.tsv')
    build = record(output / 'build.tsv')
    assert initial['best'] == final['best'] == 629
    assert build['states'] == final['live_states'] and build['arcs'] == final['live_rules']
    assert build['first_grants'] == initial['live_rules'] == build['arcs'] - build['placements']
    grants, offers = transfer.purchases(path, build, True)
    expected = transfer.endpoints(path, True)
    expected['union'] = build['permissions'], final['optimum']
    if not test:
        names = ('start', 'base', 'double', 'union', 'S0', 'C0', 'Y0')
        expected = {s: v for s, v in expected.items() if s in names}
        grants = {s: v for s, v in grants.items() if s in names}
    prefixes = dict(prefix_streams(path, test))
    assert prefixes['double'] == grants['double']
    grants.update(prefixes)
    raw = list(rows(output / 'flow.tsv'))
    assert len(raw) == (37 if test else 15) == len(grants)-1
    work = key_table(output / 'work.tsv', 'stage', 'method')
    times = key_table(output / 'time.tsv', 'stage', 'part', 'method')
    needed = {('start', 'setup', q) for q in ('read', 'project', 'boards')}
    counts = {'start': (initial['optimum'], initial['live_rules'])}
    for r in raw:
        stage, source = r['stage'], r['from']
        assert stage not in counts and source == ('start' if stage in prefixes else transfer.parent(stage, True))
        submitted, rights = grants[stage]
        prev = grants[source][1]
        old_count, active = counts[source]
        assert prev < rights and int(r['submitted']) == submitted
        assert int(r['added']) == len(rights)-len(prev) and int(r['rights']) == len(rights)
        assert int(r['active']) == active + int(r['edges']) <= build['arcs']
        assert 0 < int(r['added']) <= int(r['edges'])
        assert all(0 < int(r[k]) <= build['states'] for k in ('changed_inside', 'changed_outside'))
        assert old_count == int(r['old']) < int(r['new']) <= final['optimum']
        counts[stage] = int(r['new']), int(r['active'])
        full = work.pop((stage, 'full'))
        assert full['inside'] == int(r['active']) and full['outside'] == 2*full['inside']
        assert full['read_up'] == full['read_down'] == build['arcs'] and not full['seeds']
        scan = work.pop((stage, 'scan'))
        assert scan['read_up'] == build['arcs'] and scan['seeds'] == scan['inside'] + int(r['edges'])
        assert scan['outside'] <= full['outside'] and scan['read_down'] <= full['read_down']
        if stage not in prefixes:
            assert expected.pop(stage) == (len(rights), int(r['new']))
        needed.update((stage, 'counts', mode) for mode in ('activate', 'full', 'scan'))
    assert not work and not expected and counts.keys() == grants.keys()
    for stage in counts:
        for panel in PANELS:
            s, p = (panel+'.'+stage, 'ambiguous') if panel in ('dense', 'heldout') else (stage, panel)
            needed.update((s, p, k) for k in ('full-prices', 'full-choose'))
    assert times.keys() == needed
    if not test:
        earlier = {r['stage']: r for r in rows(path.parent / 'replies/B30/flow.tsv')}
        for r in raw:
            if r['stage'] in earlier:
                assert r == earlier[r['stage']]
    return raw, grants, offers


def method_checks(scores, counts, fresh, change, invalid):
    a, s, m, w, bad = (invalid[k] for k in ('active', 'same_basis', 'same_menu', 'wrong_tables', 'wrong_actions'))
    assert 0 <= bad <= w <= m <= s <= a == counts['active']
    guard = scores['guard']
    assert guard['held'] <= m - w and guard['held'] <= guard['unchanged']
    assert guard['vacant_held'] == guard['vacant']
    for name, cost in scores.items():
        assert sum(cost[k] for k in transfer.REASONS) == counts['markets']
        assert cost['cells'] == cost['dots'] + cost['copies']
        assert cost['cells'] + cost['held_cells'] == fresh['cells']
        if name != 'direct':
            assert all(cost[k] == change[k] for k in transfer.REASONS)
            assert cost['price_tests'] <= change['ratio_tests']
            assert cost['certified'] + cost['held'] <= change['unchanged'] + change['scaled']
        if name != 'guard':
            assert cost['terms'] == fresh['terms']
            assert not any(cost[k] for k in ('held', 'held_cells', 'vacant_held', 'basis_probes', 'role_probes'))
        if name in ('direct', 'proof'):
            assert cost['dots'] == fresh['dots'] and cost['singles'] == fresh['singles']
        assert cost['terms'] <= fresh['terms'] and cost['singles'] <= fresh['singles']
    for k in ('state_tests', 'price_tests', 'certified'):
        assert scores['proof'][k] == scores['vectors'][k]
    assert guard['copies'] == 0


def verify(inputs, chart, work, old_slots, support, check):
    path = inputs[chart]
    output = work / chart
    flow, grants, offers = branch_checks(inputs, chart, output)
    slots, roles, sizes = endpoints.catalog(output, old_slots)
    vectors = endpoints.endpoint(path, output, slots, check)
    uses = Counter(r['from'] for r in flow)
    menus = panels(output / 'menus.tsv')
    prices = panels(output / 'prices.tsv')
    changes = panels(output / 'transfer.tsv')
    methods = key_table(output / 'methods.tsv', 'stage', 'panel', 'method')
    errors = key_table(output / 'invalid.tsv', 'stage', 'panel')
    historical = prior.archived(inputs['B29'] / 'roles', False)
    native = prior.archived(path / 'roles', True)
    index = record(path / 'roles/index.tsv')
    before = inputs['B30'].parent / 'replies/B30'
    if chart == 'B30':
        for name, observed in (('menus', menus), ('transfer', changes)):
            ref = transfer.panels(before / (name+'.tsv'))
            assert all(observed[k] == ref[k] for k in observed if k in ref)
    else:
        assert menus['start', 'historical'] == transfer.panels(before / 'menus.tsv')['union', 'historical']
        historical_rows = [{k: v for k, v in r.items() if k not in ('stage', 'mode')}
                           for r in rows(before / 'decisions.tsv') if (r['stage'], r['panel']) == ('union', 'historical')]
    ties, records = (panels(output / (s+'.tsv'), True) for s in ('ties', 'decisions'))
    parents = {}
    for item in [{'stage': 'start', 'from': None}, *flow]:
        stage, source = item['stage'], item['from']
        active = {}
        for panel in PANELS:
            key = stage, panel
            summary = menus.pop(key)
            fresh = prices.pop(key)
            assert fresh['cells'] == summary['contacts']
            if panel in sizes:
                assert sizes[panel] == (summary['markets'], summary['contacts'], fresh['terms'])
            unpaid = prior.live_offers(offers, grants[stage][1], summary) if panel == 'unpaid' else None
            archived = native if stage == 'start' and panel == 'unpaid' else None
            lead, paths = ties.pop(key, []), records.pop(key, [])
            decision, crosses = prior.decisions(panel, summary, lead, paths, unpaid, historical, archived)
            if archived is not None:
                assert crosses == index['tied_crosses'] and len(lead) == index['selected_ties']
                assert summary['paths'] == index['paths']
                wrong = [dict(paths[0], lower='0'), *paths[1:]]
                must_reject(prior.decisions, panel, summary, lead, wrong, unpaid, historical, archived)
            if chart == 'B31' and key == ('start', 'historical'):
                assert [{k: v for k, v in r.items() if k != 'mode'} for r in paths] == [
                    {k: v for k, v in r.items() if k != 'panel'} for r in historical_rows]
            if stage == 'union' and panel in AMBIGUOUS:
                result = endpoints.replay(panel, roles, vectors, lead, paths, summary)
                occurrences = {q for q, v in slots.items() if v[0] == panel}
                overlap = len(occurrences.intersection(old_slots or {}))
                support.append([chart, panel, len(occurrences), overlap, sizes[panel][0], *result])
                if panel == 'dense':
                    altered = [dict(paths[0], chosen='0'), *paths[1:]]
                    must_reject(endpoints.replay, panel, roles, vectors, lead, altered, summary)
            active[panel] = decision
            if source is None:
                continue
            d = changes.pop(key)
            transfer.transition(parents[source][panel], decision, d, summary, fresh)
            data = {method: methods.pop((stage, panel, method)) for method in METHODS}
            bad = errors.pop(key)
            method_checks(data, summary, fresh, d, bad)
            if panel != 'unpaid':
                assert bad['same_basis'] == bad['same_menu'] == data['guard']['held']
                assert bad['wrong_tables'] == bad['wrong_actions'] == 0
            if key == ('union', 'historical'):
                wrong = dict(data, guard=dict(data['guard'], held=1+summary['markets']))
                must_reject(method_checks, wrong, summary, fresh, d, bad)
        if stage in uses:
            parents[stage] = active
        if source is not None:
            uses[source] -= 1
            if not uses[source]:
                del parents[source]
    assert not any((ties, records, menus, changes, errors, methods, prices, parents))
    print(chart, len(flow), 'updates,', len(native), 'ordered purchases,', len(slots),
          'independently priced split occurrences and four methods verified', flush=True)
    return slots


def digests(inputs, work):
    for chart, path in inputs.items():
        names = ['full/batches']
        if chart == 'B29':
            names.extend(('claims', 'roles/prices', 'roles/trials'))
        else:
            names.extend(('claims', 'full/restricted', 'packets', 'draws', 'counts', 'roles/prices',
                          'roles/trials', 'roles/index', 'roles/buys'))
        for name in names:
            yield chart + '/' + name, path / (name + '.tsv')
    prior_output = inputs['B30'].parent / 'replies/B30'
    for name in ('flow', 'transfer', 'menus', 'decisions'):
        yield 'prior/' + name, prior_output / (name + '.tsv')
    for chart in CHARTS:
        for name in ('catalog', 'dense', 'vectors', 'ties', 'decisions', 'prices'):
            yield chart + '/replies/' + name, work / chart / (name + '.tsv')
    yield 'commit', work / 'reply-commit.tsv'


def sources(inputs, work):
    for name, path in digests(inputs, work):
        with path.open('rb') as f:
            yield [name, path.stat().st_size, hashlib.file_digest(f, 'sha256').hexdigest()]


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--check', action='store_true')
    parser.add_argument('--original', action='store_true', help='require initial calibration clocks')
    parser.add_argument('work', type=Path)
    parser.add_argument('root', type=Path)
    args = parser.parse_args()
    if not __debug__:
        raise RuntimeError('checking requires Python assertions')
    csv.field_size_limit(2**22)
    work, root = args.work, args.root
    inputs = {'B29': root / 'larch3-A29-B29.mhdFDpuN/enrichment',
              'B30': root / 'larch3-A30-B30.H0IyfLus/enrichment',
              'B31': work.parent / 'enrichment'}
    commitment(work, True)
    policy = make_fit(work, True)
    fixture(work, args.check)
    report(work, policy, args.check)
    if args.original:
        from b31_reply_fit import FIELDS, observations
        emit(work / 'reply-calibration.tsv', FIELDS, observations(work / 'B30'), True)
    slots, support = None, []
    for chart in CHARTS:
        slots = verify(inputs, chart, work, slots, support, args.check)
    emit(work / 'reply-support.tsv',
         'chart panel occurrences in_development middles contacts positive lead_ties cases paths strict'.split(),
         support, args.check)
    for name in TABLES:
        data = []
        for chart in CHARTS:
            path = work / chart / (name+'.tsv')
            selected = {(r['stage'], r['panel']): r['method']
                        for r in rows(work / chart / 'routes.tsv')}
            for entry in ledger(path) if name in ('menus', 'transfer') else rows(path):
                if name == 'work':
                    entry['products'] = sum(int(entry[k]) for k in ('inside', 'seeds', 'outside'))
                    entry['reads'] = int(entry['read_up']) + int(entry['read_down'])
                    method = 'direct' if entry['method'] == 'full' else entry['method']
                    entry['selected'] = int(method == selected[entry['stage'], 'counts'])
                if name == 'methods':
                    entry['selected'] = int(entry['method'] == selected[entry['stage'], entry['panel']])
                if not data:
                    heading = list(entry)
                assert heading == list(entry)
                data.append([chart, *entry.values()])
        emit(work / ('reply-'+name+'.tsv'), ['chart', *heading], data, args.check)
    emit(work / 'reply-sources.tsv', 'source bytes sha256'.split(), sources(inputs, work), args.check)


if __name__ == '__main__':
    main()
