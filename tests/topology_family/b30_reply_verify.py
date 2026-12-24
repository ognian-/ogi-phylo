"""Reconcile B30 contact ledgers with the sealed B29/B30 grammar inventories."""
import argparse
import hashlib
from collections import Counter, defaultdict
from pathlib import Path
from statistics import median

import b29_reply_verify as prior
from b29_reply_verify import emit, key_table, record, rows
import b30_reply_control as controls


PANELS = ('historical', 'ambiguous', 'unpaid', 'heldout')
METHODS = ('direct', 'post', 'current', 'prior', 'proof', 'factor')
CHARTS = ('B29', 'B30')
REASONS = ('unchanged', 'scaled', 'refresh', 'menu_change', 'vacant')


def source_paths(inputs, work):
    for phase, base in inputs.items():
        names = ['claims', 'full/batches', 'roles/prices', 'roles/trials']
        if phase != 'B28':
            names += ['full/restricted', 'packets', 'draws', 'counts', 'roles/index', 'roles/scope', 'roles/buys']
        for name in names:
            yield phase + '/' + name, base / (name + '.tsv')
    saved = inputs['B29'].parent / 'replies/B29'
    for name in ('flow', 'transfer', 'menus'):
        yield 'development/' + name, saved / (name + '.tsv')
    for phase in CHARTS:
        for name in ('catalog', 'examples', 'ties', 'decisions', 'prices'):
            yield phase + '/replies/' + name, work / phase / (name + '.tsv')
    yield 'protocol', work / 'protocol.txt'
    yield 'joint-control', work / 'joint.txt'


def digests(inputs, work):
    for name, path in source_paths(inputs, work):
        with path.open('rb') as f:
            yield name, path.stat().st_size, hashlib.file_digest(f, 'sha256').hexdigest()


def read(path):
    for r in rows(path):
        if r['stage'].startswith('heldout.'):
            assert r['panel'] == 'ambiguous'
            r['stage'], r['panel'] = r['stage'][8:], 'heldout'
        yield r


def panels(path, many=False):
    data = defaultdict(list) if many else {}
    for r in read(path):
        key = r.pop('stage'), r.pop('panel')
        if many:
            data[key].append(r)
        else:
            assert key not in data, (path, key)
            if 'method' in r:
                assert r.pop('method') == 'full'
            data[key] = {k: int(v) for k, v in r.items()}
    return data


def extensions(path):
    """Independently collect both histories' first 400,000 draws by probe number."""
    starts = [int(r['first_probe']) for r in rows(path / 'draws.tsv')]
    shared = [set() for _ in starts]
    i = 0
    with (path / 'packets.tsv').open() as f:
        next(f)
        for line in f:
            _, probe, l, u, _ = line.split()
            probe = int(probe)
            while i + 1 < len(starts) and probe >= starts[i+1]:
                i += 1
            if i >= 4 and probe - starts[i] < 400_000:
                shared[i].update((int(l), int(u)))
    for s in shared:
        s.discard(0)
    assert shared[4::2] == shared[5::2]
    return shared[4::2]


def purchases(path, build, test):
    """Reconstruct grant sets from acquisition, before reading any reply prices."""
    grants = {}
    for name, n, rights, markets in prior.branches(path, build, True):
        if name in ('128', '2048'):
            continue
        if test:
            name = name.replace('P', 'C')
        elif name not in ('start', 'base', 'double', 'union', 'P0', 'Y0'):
            continue
        grants[name] = n, rights
    if test:
        prefixes = extensions(path)
        base = grants['base'][1]
        for j, s in enumerate(prefixes):
            grants['S' + str(j)] = len(s), base | s
        grants['S-all'] = sum(map(len, prefixes)), base.union(*prefixes)
    return grants, markets


def endpoints(path, test):
    """The paired endpoints have independent counts made in the acquisition branch."""
    if not test:
        data = dict(prior.counts(path, True))
        return {k: data[k] for k in ('base', 'P0', 'Y0')}
    counts = {}
    for row in rows(path / 'counts.tsv'):
        stage, panel, arm = (int(row[k]) for k in ('stage', 'panel', 'arm'))
        if stage not in (1, 3) and panel != 3:
            continue
        name = ('base', 'CY'[arm] + str(panel), 'CY'[arm] + '-all', 'S' + str(panel), 'S-all')[stage]
        assert name not in counts
        counts[name] = int(row['rights']), int(row['count'])
    assert len(counts) == 16
    return counts


def parent(name, test):
    if name in ('double', 'union', 'base'):
        return 'start'
    if not test or name.startswith('S'):
        return 'base'
    return 'S' + name[1:]


def transition(previous, current, d, menu, fresh):
    assert sum(d[k] for k in REASONS) == menu['markets']
    assert d['retained'] == menu['contacts'] == fresh['cells'] == fresh['dots']
    assert d['both_positive'] + d['new_positive'] == menu['positive']
    assert d['new_positive'] <= d['changed_h'] <= d['changed_price'] <= d['retained']
    invalid = set()
    if current.unpaid is not None:
        invalid = {m for m, old in previous.unpaid.items() if old != current.unpaid.get(m)}
        assert d['reservation_changed'] == len(current.admitted ^ previous.admitted)
    else:
        assert d['reservation_changed'] == 0
    assert len(invalid) == d['menu_change']
    for k, attr in [('ties_changed', 'ties'), ('best_set_changed', 'winners'), ('ordered_changed', 'selected')]:
        a, b = getattr(previous, attr), getattr(current, attr)
        assert d[k] == sum(a.get(m) != b.get(m) for m in (a.keys() | b.keys()) - invalid)
    lost = 0
    for m in (previous.selected.keys() & current.selected.keys()) - invalid:
        eligible = {x[0] for x in current.selected[m]}
        lost += any(x[0] in eligible and x not in current.winners[m] for x in previous.selected[m])
    assert lost == d['strict_loss'] <= d['ordered_changed']


def methods(data, menu, fresh, change, aliases):
    """Check that the ablation really recomputes every price, and accounts for each saving."""
    for name, v in data.items():
        assert v['terms'] == fresh['terms']
        assert v['cells'] == fresh['cells'] == sum(v[k] for k in ('identity', 'copies', 'zero', 'dots'))
        assert 0 <= v['singles'] <= fresh['singles']
        assert sum(v[k] for k in REASONS) == menu['markets']
        if name != 'direct':
            assert all(v[k] == change[k] for k in REASONS)
        if name in ('direct', 'post', 'proof'):
            assert v['dots'] == fresh['cells'] and v['singles'] == fresh['singles']
        if name in ('post', 'current', 'prior'):
            assert v['price_tests'] == change['ratio_tests']
        if name in ('proof', 'factor'):
            assert v['certified'] + aliases['missed_scale'] == change['unchanged'] + change['scaled']
            assert v['price_tests'] <= change['ratio_tests']
            assert v['identity'] + v['copies'] + v['zero'] <= v['covered'] <= v['cells']
    for k in ('factor_tests', 'support_checks', 'price_tests', 'certified', 'covered'):
        assert data['proof'][k] == data['factor'][k]
    old = data['prior']
    assert aliases['retained'] == fresh['cells']
    assert aliases['wrong'] <= aliases['duplicated'] <= aliases['retained']
    assert aliases['broken_markets'] <= aliases['wrong']
    assert aliases['role_candidates'] == old['probes'] == old['vector_aliases'] + old['rejected']
    assert aliases['split_roles'] <= aliases['bad_roles'] == old['rejected']
    assert data['current']['dots'] <= old['dots'] and data['current']['vector_aliases'] >= old['vector_aliases']


def timed(chart, stage, panel, serial, root, uses, trials, indexes):
    """Pair methods in a round. Each method must run once in every position."""
    n = len(METHODS)
    times = {}
    for name in METHODS:
        observed = []
        for j in range(n):
            data = trials.pop((stage, panel, str(j), name))
            assert METHODS[(data['position'] + serial + PANELS.index(panel) + j) % n] == name
            assert 0 <= data['position'] < n and min(data['compute_ns'], data['dispose_ns']) > 0
            observed.append(data['compute_ns'] + data['dispose_ns'])
        times[name] = observed
    for name, costs in times.items():
        setup = indexes.get((root, panel, name), {}).get('cpu_ns', 0)
        assert (name in ('prior', 'factor')) == (setup > 0)

        def ratio(control, charge=0):
            return round(1_000_000 * median((v + charge) / ref for v, ref in zip(costs, times[control])))

        allocated = setup / uses
        yield [chart, stage, panel, name, round(median(costs)), setup, uses, ratio('direct'),
               ratio('direct', setup), ratio('direct', allocated), ratio('post', allocated),
               ratio('proof', allocated), sum(a + allocated < b for a, b in zip(costs, times['direct']))]


def branch_checks(inputs, chart, output):
    test = chart == 'B30'
    old = inputs['B29' if test else 'B28']
    path = inputs[chart]
    initial = record(old / 'full/batches.tsv')
    final = record(path / 'full/batches.tsv')
    build = record(output / 'build.tsv')
    assert initial['best'] == final['best'] == 629
    assert build['states'] == final['live_states'] and build['arcs'] == final['live_rules']
    assert build['first_grants'] == initial['live_rules'] == build['arcs'] - build['placements']
    grants, offers = purchases(path, build, test)
    expected = endpoints(path, test)
    expected['union'] = build['permissions'], final['optimum']
    raw = list(rows(output / 'flow.tsv'))
    assert len(raw) == (18 if test else 5) == len(grants) - 1
    work = key_table(output / 'work.tsv', 'stage', 'method')
    times = key_table(output / 'time.tsv', 'stage', 'part', 'method')
    assert len(work) == 1 + len(raw) and all(t['cpu_ns'] > 0 for t in times.values())
    required = {('start', 'setup', op) for op in ('read', 'project', 'boards')}
    required.add(('double', 'counts', 'scan'))
    for stage in grants:
        if stage != 'start':
            required.update((stage, 'counts', op) for op in ('activate', 'full'))
        for panel in PANELS:
            s, p = ('heldout.' + stage, 'ambiguous') if panel == 'heldout' else (stage, panel)
            required.update((s, p, op) for op in ('full-prices', 'full-choose'))
    assert times.keys() == required
    counts = {'start': (initial['optimum'], initial['live_rules'])}
    for r in raw:
        stage, source = r['stage'], r['from']
        assert stage not in counts and source == parent(stage, test)
        n, rights = grants[stage]
        _, prev = grants[source]
        old_count, active = counts[source]
        assert prev < rights and int(r['submitted']) == n
        assert int(r['added']) == len(rights) - len(prev) and int(r['rights']) == len(rights)
        assert int(r['active']) == active + int(r['edges']) <= build['arcs']
        assert all(0 < int(r[k]) <= build['states'] for k in ('changed_inside', 'changed_outside'))
        assert old_count == int(r['old']) < int(r['new']) <= final['optimum']
        counts[stage] = int(r['new']), int(r['active'])
        full = work[stage, 'full']
        assert full['inside'] == int(r['active']) and full['outside'] == 2 * full['inside']
        assert full['read_up'] == full['read_down'] == build['arcs'] and not full['seeds']
        if stage != 'double':
            assert expected.pop(stage) == (len(rights), int(r['new']))
        else:
            scan = work[stage, 'scan']
            assert scan['read_up'] == build['arcs'] and scan['seeds'] == scan['inside'] + int(r['edges'])
    assert not expected and counts.keys() == grants.keys()
    if not test:
        old_flow = {r['stage']: r for r in rows(path.parent / 'replies/B29/flow.tsv')}
        assert all(r == old_flow[r['stage']] for r in raw)
    return raw, grants, offers


def verify(inputs, chart, output, timings, evidence):
    path = inputs[chart]
    base = inputs['B28' if chart == 'B29' else 'B29']
    flow, grants, offers = branch_checks(inputs, chart, output)
    indexed = Counter(r['from'] for r in flow)
    menus = panels(output / 'menus.tsv')
    prices = panels(output / 'prices.tsv')
    changes = panels(output / 'transfer.tsv')
    equal = key_table(output / 'equalities.tsv', 'stage', 'panel')
    trees = controls.catalog(output / 'catalog.tsv')
    samples = controls.controls(output / 'examples.tsv')
    # Compare literal splits at a given middle. Numeric slot IDs are local.
    def slots(path):
        names = {p: set() for p in ('ambiguous', 'heldout')}
        for row in rows(path):
            names[row['panel']].add((row['middle'], row['parent'], row['left']))
        assert names['ambiguous'].isdisjoint(names['heldout'])
        return names

    before = slots(output.parent / 'B29/catalog.tsv')
    current = slots(output / 'catalog.tsv')
    evidence.append([chart, *(samples[name] for name in ('scaled', 'unchanged', 'missed', 'split', 'invalid', 'menu')),
                     *(len(v) for v in current.values()),
                     *(len(v & old) for v in current.values() for old in before.values())])
    raw = key_table(output / 'methods.tsv', 'stage', 'panel', 'method')
    trials = key_table(output / 'trials.tsv', 'stage', 'panel', 'trial', 'method')
    prep = key_table(output / 'prepare.tsv', 'stage', 'panel', 'method')
    assert set(prep) == {(s, p, k) for s in indexed for p in PANELS for k in ('prior', 'factor')}
    assert all(r['bytes'] > 0 and r['cpu_ns'] > 0 for r in prep.values())
    if chart == 'B29':
        for name, result in (('menus', menus), ('transfer', changes)):
            saved = panels(path.parent / 'replies/B29' / (name + '.tsv'))
            assert all(saved[k] == v for k, v in result.items() if k[1] != 'heldout')
    ties, choices = (panels(output / (s + '.tsv'), True) for s in ('ties', 'decisions'))
    earlier = prior.archived(base / 'roles', False)
    start = prior.archived(path / 'roles', True)
    native = record(path / 'roles/index.tsv')
    parents = {}
    uses = indexed.copy()
    for serial, item in enumerate([{'stage': 'start', 'from': None}, *flow]):
        stage, source = item['stage'], item['from']
        snapshots = {}
        for panel in PANELS:
            key = stage, panel
            summary = menus.pop(key)
            fresh = prices.pop(key)
            assert fresh['cells'] == summary['contacts']
            if panel in trees:
                assert trees[panel] == (summary['markets'], summary['contacts'], fresh['terms'])
            unpaid = prior.live_offers(offers, grants[stage][1], summary) if panel == 'unpaid' else None
            archived = start if stage == 'start' and panel == 'unpaid' else None
            lead, paths = ties.pop(key, []), choices.pop(key, [])
            decisions, crosses = prior.decisions(panel, summary, lead, paths, unpaid, earlier, archived)
            if archived is not None:
                assert crosses == native['tied_crosses'] and len(lead) == native['selected_ties']
                assert summary['paths'] == native['paths']
                wrong = [dict(paths[0], lower='0'), *paths[1:]]
                prior.must_reject(prior.decisions, panel, summary, lead, wrong, unpaid, earlier, archived)
            snapshots[panel] = decisions
            if source is None:
                continue
            d = changes.pop(key)
            transition(parents[source][panel], decisions, d, summary, fresh)
            data = {method: raw.pop((stage, panel, method)) for method in METHODS}
            methods(data, summary, fresh, d, equal.pop(key))
            timings.extend(timed(chart, stage, panel, serial, source, indexed[source], trials, prep))
            if stage == 'union' and panel == 'historical':
                wrong = dict(d, strict_loss=d['strict_loss'] + 1)
                prior.must_reject(transition, parents[source][panel], decisions, wrong, summary, fresh)
        if stage in indexed:
            parents[stage] = snapshots
        if source is not None:
            uses[source] -= 1
            if not uses[source]:
                del parents[source]
    assert not any((raw, equal, trials, menus, changes, prices, ties, choices, parents))
    print(chart, len(flow), 'updates,', len(start), 'ordered purchases,', sum(samples.values()),
          'independently repriced examples and six methods verified')


def contact_evidence(work):
    """Show old equal contacts that split and a case the certificate missed."""
    for phase in CHARTS:
        shown = set()
        for row in rows(work / phase / 'examples.tsv'):
            where = row['panel'], row['category']
            if where in shown or row['category'] not in ('split', 'missed'):
                continue
            shown.add(where)
            old = controls.numbers(row, 'before_contact')
            new = controls.numbers(row, 'after_contact')
            enabled = controls.numbers(row, 'after_enabled')
            lower = int(row['lower'])
            upper = len(enabled) - lower
            same = defaultdict(list)
            for q, x in enumerate(old):
                if enabled[q // upper] and enabled[lower + q % upper]:
                    same[x].append(q)
            if row['category'] == 'split':
                u, v = next((ids[0], q) for ids in same.values() for q in ids if new[ids[0]] != new[q])
            else:
                ids = [q for q, x in enumerate(old) if x]
                if not ids:
                    assert not any(new)
                    ids = same[0]
                u, v = ids[0], ids[-1]
            yield [phase, row['stage'], row['panel'], row['middle'], row['category'], u, v,
                   old[u], old[v], new[u], new[v]]


def join(work, name, check):
    entries = []
    for phase in CHARTS:
        path = work / phase / (name + '.tsv')
        for row in read(path) if name in ('menus', 'transfer') else rows(path):
            if name in ('prepare', 'linear'):
                row.pop('cpu_ns')
            if not entries:
                heading = list(row)
            assert list(row) == heading
            entries.append([phase, *row.values()])
    emit(work / ('reply-' + name + '.tsv'), ['chart', *heading], entries, check)


def joint_control(chart, output):
    """The decision certificate is identical in all four follow-up methods."""
    plan = list(rows(output / 'flow.tsv'))
    uses = Counter(r['from'] for r in plan)
    prep = key_table(output / 'prepare.tsv', 'stage', 'panel', 'method')
    linear = key_table(output / 'linear.tsv', 'stage', 'panel')
    assert set(linear) == {(s, p) for s in uses for p in ('ambiguous', 'heldout')}
    for (stage, panel), index in linear.items():
        original = prep[stage, panel, 'factor']
        assert all(index[k] == original[k] for k in ('duplicates', 'bytes'))
        assert index['comparisons'] and index['cpu_ns'] > 0
    data = key_table(output / 'joint.tsv', 'stage', 'panel', 'trial', 'method')
    primary = key_table(output / 'methods.tsv', 'stage', 'panel', 'method')
    options = ('proof', 'current', 'prior', 'factor')
    for serial, item in enumerate(plan, 1):
        stage, source = item['stage'], item['from']
        for panel in ('ambiguous', 'heldout'):
            proof = primary[stage, panel, 'proof']
            baseline = []
            for name in options:
                work = primary[stage, panel, name]
                times = []
                for j in range(8):
                    r = data.pop((stage, panel, str(j), name))
                    slot = r['position']
                    assert 0 <= slot < 4 and options[(serial + PANELS.index(panel) + j + slot) % 4] == name
                    assert all(r[k] == work[k] for k in ('terms', 'dots', 'zero', 'copies', 'identity',
                                                         'vector_aliases', 'probes'))
                    assert all(r[k] == proof[k] for k in ('factor_tests', 'price_tests', 'certified', 'covered'))
                    assert min(r['compute_ns'], r['dispose_ns']) > 0
                    times.append(r['compute_ns'] + r['dispose_ns'])
                if name == 'proof':
                    baseline = times
                prep_ns = 0
                if name == 'factor':
                    prep_ns = linear[source, panel]['cpu_ns']
                if name == 'prior':
                    prep_ns = prep[source, panel, name]['cpu_ns']

                def ratio(cost):
                    return round(1_000_000 * median((v + cost) / y for v, y in zip(times, baseline)))

                allocated = prep_ns / uses[source]
                yield [chart, stage, panel, name, round(median(times)), prep_ns, uses[source],
                       ratio(0), ratio(prep_ns), ratio(allocated),
                       sum(v + allocated < y for v, y in zip(times, baseline))]
    assert not data


def costs(primary, paired):
    """Local query costs. Exclude the empty unpaid union in both charts."""
    for experiment, records, baseline, repeats in (
            ('main', primary, 'direct', 6), ('joint', paired, 'proof', 8)):
        grouped = defaultdict(list)
        for r in records:
            chart, stage, panel, method = r[:4]
            if stage == 'union' and panel == 'unpaid':
                continue
            scale = 'single' if stage == 'double' else 'bulk'
            grouped[chart, scale, panel, method].append(r)
        for key, group in grouped.items():
            assert len(group) == len(grouped[(*key[:3], baseline)])
            yield [experiment, *key, baseline, len(group),
                   *(round(median(r[k] for r in group)) for k in (4, 5, 7, 8, 9)),
                   sum(r[9] < 1_000_000 for r in group), sum(r[-1] for r in group),
                   repeats * len(group)]


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--check', action='store_true')
    parser.add_argument('work', type=Path)
    parser.add_argument('root', type=Path)
    a = parser.parse_args()
    if not __debug__:
        raise RuntimeError('checking requires Python assertions')
    inputs = {'B28': a.root / 'larch3-A28-B28.6yV6R34x/enrichment',
              'B29': a.root / 'larch3-A29-B29.mhdFDpuN/enrichment',
              'B30': a.work.parent / 'enrichment'}
    timings, evidence = [], []
    for phase in CHARTS:
        verify(inputs, phase, a.work / phase, timings, evidence)
    for name in ('build', 'flow', 'work', 'menus', 'transfer', 'methods', 'equalities', 'prepare', 'linear'):
        join(a.work, name, a.check)
    emit(a.work / 'reply-controls.tsv',
         ('chart scaled unchanged missed split invalid menu ambiguous heldout '
          'ambiguous_in_main29 ambiguous_in_extra29 heldout_in_main29 heldout_in_extra29').split(),
         evidence, a.check)
    emit(a.work / 'reply-examples.tsv',
         'chart stage panel middle kind cell0 cell1 prior0 prior1 current0 current1'.split(),
         contact_evidence(a.work), a.check)
    emit(a.work / 'reply-timing.tsv',
         ('chart stage panel method median_ns setup_ns uses warm_ppm cold_ppm allocated_ppm '
          'vs_post_ppm vs_proof_ppm allocated_wins').split(), timings, a.check)
    joint = [r for c in CHARTS for r in joint_control(c, a.work / c)]
    emit(a.work / 'reply-joint-timing.tsv',
         ('chart stage panel method median_ns setup_ns uses warm_ppm cold_ppm allocated_ppm '
          'allocated_wins').split(), joint, a.check)
    emit(a.work / 'reply-costs.tsv',
         ('experiment chart scale panel method baseline updates median_ns setup_ns warm_ppm '
          'cold_ppm allocated_ppm faster_updates faster_rounds rounds').split(),
         costs(timings, joint), a.check)
    emit(a.work / 'reply-sources.tsv', ('source', 'bytes', 'sha256'), digests(inputs, a.work), a.check)


if __name__ == '__main__':
    main()
