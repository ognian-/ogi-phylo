"""Reconcile update branches, current menus and optimal actions with the sealed archives."""
import argparse
import csv
import hashlib
import io
from collections import defaultdict
from itertools import islice
from pathlib import Path
from statistics import median
from typing import NamedTuple


PANELS = ('historical', 'ambiguous', 'unpaid')


class Snapshot(NamedTuple):
    ties: dict
    winners: dict
    selected: dict
    admitted: set
    unpaid: dict | None
    responses: dict


def rows(path):
    with path.open() as f:
        yield from csv.DictReader(f, delimiter='\t')


def key_table(path, *keys):
    data = {}
    for r in rows(path):
        k = tuple(r.pop(name) for name in keys)
        k = k[0] if len(k) == 1 else k
        assert k not in data, (path, k)
        data[k] = {name: int(v) for name, v in r.items()}
    return data


def record(path):
    r, = rows(path)
    return {k: int(v) for k, v in r.items()}


def emit(path, heading, entries, check):
    f = io.StringIO()
    out = csv.writer(f, delimiter='\t', lineterminator='\n')
    out.writerow(heading)
    out.writerows(entries)
    if check:
        assert path.read_text() == f.getvalue(), path
    else:
        path.write_text(f.getvalue())


def sources(inputs, work):
    for phase, base in inputs.items():
        names = ['claims', 'full/batches', 'roles/prices', 'roles/trials']
        if phase != 'B27':
            names += ['full/restricted', 'packets', 'draws', 'counts', 'roles/index', 'roles/scope', 'roles/buys']
        for name in names:
            yield phase + '/' + name, base / (name + '.tsv')
    for phase in ('B28', 'B29'):
        for name in ('ties', 'decisions'):
            yield phase + '/replies/' + name, work / phase / (name + '.tsv')
    for name in ('cases', 'actions', 'cuts'):
        yield 'B28/replies/' + name, inputs['B28'].parent / 'replies' / ('reply-' + name + '.tsv')
    yield 'protocol', work / 'protocol.txt'
    yield 'local-control', work / 'local.txt'


def digests(inputs, work):
    for name, path in sources(inputs, work):
        with path.open('rb') as f:
            yield name, path.stat().st_size, hashlib.file_digest(f, 'sha256').hexdigest()


def pair(q):
    l, u = q.split(',')
    return int(l), int(u)


def archived(roles, live):
    """Recover all archived legal responses by ordered trial and verify each native winner."""
    trials = [r for r in rows(roles / 'trials.tsv') if int(r['first']) >= 0]
    if not live:
        trials = trials[:773]
    else:
        marked = {int(r['trial']): int(r['path']) for r in rows(roles / 'buys.tsv') if r['policy'] == 'all'}
    answers = {}
    prices = rows(roles / 'prices.tsv')
    serial = 0
    for r in trials:
        selected = None
        leads = tuple((int(r['l' + i]), int(r['u' + i])) for i in ('0', '1'))
        assert r['middle'] not in answers and int(r['first']) == serial
        menu = []
        for j in ('0', '1'):
            values = {}
            n = int(r['legal' + j])
            for price in islice(prices, n):
                assert int(price['path']) == serial and price['trial'] == r['trial'] and price['lead'] == j
                q = int(price['lower']), int(price['upper'])
                assert q not in values and not set(leads[int(j)]) & set(q)
                values[q] = int(price['gain'])
                if live and serial == marked[int(r['trial'])]:
                    selected = int(j), q
                serial += 1
            assert len(values) == n > 0
            menu.append(values)
        if live:
            best = max(((i, q) for i in (0, 1) for q in menu[i]), key=lambda k: menu[k[0]][k[1]])
            assert selected == best
            marked.pop(int(r['trial']))
        answers[r['middle']] = leads, menu
    if live:
        assert not marked and next(prices, None) is None
    return answers


def branches(path, build, fresh):
    """Replay the independent streams without sorting their first arrivals."""
    draws = list(rows(path / 'draws.tsv'))
    assert len(draws) == 12
    streams = [set() for _ in draws]
    first = {}
    double = set()
    doubles = set()
    i, last = 0, -1
    with (path / 'packets.tsv').open() as f:
        assert f.readline().strip() == 'source\tprobe\tlower\tupper\tproxy'
        for line in f:
            source, probe, l, u, _ = line.split()
            probe, l, u = map(int, (probe, l, u))
            assert source == '0' and last < probe
            while i + 1 < 12 and probe >= int(draws[i+1]['first_probe']):
                i += 1
            last = probe
            if l and u:
                doubles.add((l, u))
            if i == (0 if fresh else 1):
                if not double and l and u:
                    double = {l, u}
                for x in l, u:
                    if x and len(first) < 2048:
                        first[x] = None
            streams[i].update((l, u))
    for j, s in enumerate(streams):
        s.discard(0)
        assert len(s) == int(draws[j]['rights'])
    all_rights = set.union(*streams)
    assert min(all_rights) == 1 and max(all_rights) == len(all_rights) == build['permissions']
    names = {x for q in doubles for x in q}
    splits = {}
    with (path / 'claims.tsv').open() as f:
        assert f.readline().strip() == 'parent\tleft\tright'
        for n, line in enumerate(f, 1):
            if n in names:
                splits[n] = line.split()
    assert n == len(all_rights)
    menus = defaultdict(set)
    for l, u in doubles:
        m = splits[l][0]
        assert m in splits[u][1:]
        menus[m].add((l, u))
    native = record(path / 'roles/index.tsv')
    assert len(doubles) == native['distinct_doubles'] and len(menus) == native['groups']
    menus = {k: v for k, v in menus.items() if len(v) >= 2}
    base = streams[:4] if fresh else streams[1::3]
    new = set.union(*base)
    yield 'start', 0, set(), menus
    yield 'double', 2, double, menus
    yield '128', 128, set(list(first)[:128]), menus
    yield '2048', 2048, set(first), menus
    yield 'union', len(all_rights), all_rights, menus
    yield 'base', sum(map(len, base)), new, menus
    for label, extensions in (('P', streams[4::2] if fresh else streams[::3]),
                              ('Y' if fresh else 'R', streams[5::2] if fresh else streams[2::3])):
        for j, s in enumerate(extensions):
            yield label + str(j), len(s), new | s, menus
        yield label + '-all', sum(map(len, extensions)), new.union(*extensions), menus


def counts(path, fresh):
    if fresh:
        for r in rows(path / 'counts.tsv'):
            if r['stage'] != '1' and r['panel'] != '3':
                continue
            label = 'PY'[int(r['arm'])]
            stage = ('base', label + r['panel'], label + '-all')[int(r['stage'])]
            yield stage, (int(r['rights']), int(r['count']))
    else:
        for r in rows(path / 'counts.tsv'):
            if (r['panel'], r['arm'], r['limit']) == ('4', '1', '0'):
                yield 'base', (int(r['distinct_rights']), int(r['count']))


def grouped(path):
    groups = defaultdict(list)
    for r in rows(path):
        groups[r['stage'], r['panel']].append(r)
    return groups


def must_reject(test, *args):
    try:
        test(*args)
    except AssertionError:
        return
    raise AssertionError('accepted damaged ' + test.__name__)


def live_offers(menu, grants, summary):
    active = {}
    cells = 0
    for m, offered in menu.items():
        sale = {(l, u) for l, u in offered if l not in grants and u not in grants}
        if len(sale) < 2:
            continue
        active[m] = sale
        cells += len({l for l, _ in sale}) * len({u for _, u in sale})
    assert len(menu) == summary['markets'] and len(active) == summary['active']
    assert sum(map(len, active.values())) == summary['offers'] and cells == summary['contacts']
    return active


def decisions(panel, summary, ties, receipts, unpaid, earlier, native):
    """Recover each named winning set, including all paths tied across the two leads."""
    tied, admitted, winners, chosen = {}, set(), defaultdict(set), defaultdict(set)
    distinct = 0
    for r in ties:
        m = r['middle']
        pairs = r['leads'].split('|')
        assert m not in tied and len(pairs) == len(set(pairs))
        tied[m] = set()
        if int(r['retained']):
            admitted.add(m)
        for label in pairs:
            a, b = map(pair, label.split('/'))
            assert a != b
            tied[m].add((a, b))
            if panel == 'unpaid':
                offers = unpaid[m]
                assert a in offers and b not in offers
                assert any(l == b[0] for l, _ in offers) and any(u == b[1] for _, u in offers)
            if panel == 'historical':
                assert (a, b) == earlier[m][0]
        distinct += len({b for a, b in tied[m]})
    assert len(tied) == summary['tied_markets'] and sum(map(len, tied.values())) == summary['lead_ties']
    if panel == 'unpaid':
        assert len(admitted) == summary['accepted']
        reserved = set()
        for middle in admitted:
            names = {x for q in unpaid[middle] for x in q}
            assert not names & reserved
            reserved.update(names)
        for middle in tied.keys() - admitted:
            assert any(x in reserved for q in unpaid[middle] for x in q)
    totals, responses = defaultdict(int), defaultdict(set)
    for r in receipts:
        m = r['middle']
        leads = pair(r['lead0']), pair(r['lead1'])
        side = int(r['ordered'])
        second = [list(map(pair, r['second' + k].split('|'))) for k in ('0', '1')]
        action = int(r['lower']), int(r['upper'])
        assert side in (0, 1) and second[side][0] == action and int(r['chosen']) > 0
        assert all(len(q) == len(set(q)) and all(not set(a) & set(x) for x in q)
                   for a, q in zip(leads, second))
        optimal = [side]
        if int(r['maxima']) != len(second[side]):
            assert side == 0 and int(r['maxima']) == len(second[0]) + len(second[1])
            optimal.append(1)
        key = leads, side, action
        assert key not in chosen[m]
        chosen[m].add(key)
        for k in optimal:
            winners[m].update((leads, k, q) for q in second[k])
        for k in (0, 1):
            responses[m].update((leads, k, q) for q in second[k])
        if panel != 'historical':
            assert leads in tied[m] and (m in admitted) == bool(int(r['reserved']))
        if panel == 'unpaid':
            legal = [{q for q in unpaid[m] if q != leads[0] and not set(q) & set(a)} for a in leads]
            assert sum(map(len, legal)) == int(r['paths'])
            assert all(set(s) <= q for s, q in zip(second, legal))
        if not int(r['reserved']):
            continue
        if panel == 'historical' or native is not None:
            reference = earlier if panel == 'historical' else native
            expected, values = reference[m]
            assert expected == leads and int(r['paths']) == sum(map(len, values))
            assert all(set(s) <= q.keys() for s, q in zip(second, values))
            if native is not None:
                best = max(v for q in values for v in q.values())
                assert int(r['chosen']) == best
                assert [(k, q) for k in optimal for q in second[k]] == [
                    (k, q) for k in (0, 1) for q, v in values[k].items() if v == best]
                assert second == [[q for q, v in d.items() if v == max(d.values())] for d in values]
        totals['cases'] += 1
        totals['paths'] += int(r['paths'])
        totals['best_paths'] += int(r['maxima'])
        totals['joint_ties'] += int(r['maxima']) > 1
        totals['shared_best'] += bool(set(second[0]) & set(second[1]))
    for k in ('cases', 'paths', 'best_paths', 'joint_ties', 'shared_best'):
        assert totals[k] == summary[k], (panel, k, totals[k], summary[k])
    if panel == 'historical':
        assert winners.keys() == earlier.keys() and summary['cases'] == 773
    if native is not None:
        assert winners.keys() & admitted == native.keys()
    return Snapshot(tied, winners, chosen, admitted, unpaid, responses), distinct


def refresh(before, after, d, menu, fresh, cached):
    assert d['unchanged'] + d['scaled'] + d['refresh'] + d['menu_change'] + d['vacant'] == menu['markets']
    assert menu['positive'] == d['both_positive'] + d['new_positive'] <= d['retained'] == menu['contacts']
    assert d['new_positive'] <= d['changed_h'] <= d['changed_price'] <= d['retained']
    assert cached['roles'] == fresh['roles'] == cached['recomputed'] + cached['role_reuse']
    assert fresh['dots'] == fresh['cells'] == cached['cells'] == d['retained']
    assert cached['price_reuse'] == d['retained'] - d['changed_price']
    assert all(cached[k] <= fresh[k] for k in ('terms', 'dots', 'singles'))
    if after.unpaid is not None:
        invalid = {m for m in before.unpaid if before.unpaid[m] != after.unpaid.get(m)}
        assert d['menu_change'] == len(invalid)
        assert d['reservation_changed'] == len(before.admitted ^ after.admitted)
    else:
        invalid = set()
        assert d['menu_change'] == d['reservation_changed'] == 0
    for k, a, b in zip(('ties_changed', 'best_set_changed', 'ordered_changed'), before, after):
        assert d[k] == sum(a.get(m) != b.get(m) for m in (a.keys() | b.keys()) - invalid)
    lost = hidden = side_changes = 0
    for m in (before.selected.keys() | after.selected.keys()) - invalid:
        old, selected = before.selected.get(m, set()), after.selected.get(m, set())
        best = after.winners.get(m, set())
        # A previous winner with the same two leads remains legal. Its absence
        # from every current maximum is equivalent to strict loss.
        eligible = {x[0] for x in selected}
        lost += any(x[0] in eligible and x not in best for x in old)
        hidden += old == selected and before.winners.get(m, set()) != best
        side_changes += before.responses.get(m) != after.responses.get(m)
    assert lost == d['strict_loss'] <= d['ordered_changed']
    return side_changes, hidden


def examples(before, after):
    """Keep the first concrete failure of each kind with a fixed pair of leads."""
    shown = set()
    for m in sorted(before.selected.keys() & after.selected.keys()):
        newer = {x[0]: x for x in after.selected[m]}
        for old in sorted(before.selected[m]):
            pair = old[0]
            if pair not in newer:
                continue
            now = newer[pair]

            def names(paths):
                return '|'.join(f'{k},{q[0]},{q[1]}' for a, k, q in sorted(paths) if a == pair)

            first, last = names(before.winners[m]), names(after.winners[m])
            if old not in after.winners[m]:
                reason = 'loss'
            elif before.selected[m] == after.selected[m] and first != last:
                reason = 'same_first'
            else:
                continue
            if reason not in shown:
                shown.add(reason)
                yield [m, reason, *(f'{l},{u}' for l, u in pair), names([old]), names([now]), first, last]


def cut_control(source, phase, summary):
    for stem, fields in (
        ('cases', {'markets': 'middles', 'lead_ties': 'tied_pairs', 'cases': 'cases', 'paths': 'paths'}),
        ('actions', {'shared_best': 'shared_best', 'strict': 'strict_gain'}),
        ('cuts', {'positive': 'live_rectangles'}),
    ):
        before = key_table(source / ('reply-' + stem + '.tsv'), 'panel')[phase + '-cuts']
        for target, label in fields.items():
            assert summary[target] == before[label], (phase, target)


def local_control(output, phase, mode):
    """Check all paired measurements against direct-price work and scale decisions."""
    costs = key_table(output / 'prices.tsv', 'stage', 'panel', 'method')
    change = key_table(output / 'transfer.tsv', 'stage', 'panel')
    counts = {r['stage']: int(r['new']) for r in rows(output / 'flow.tsv')}
    data = grouped(output / (mode + '.tsv'))
    stages = ('double', '128', 'base', 'P0', 'Y0' if phase == 'B29' else 'R0', 'union')
    reasons = ('unchanged', 'scaled', 'refresh', 'menu_change', 'vacant')
    for stage in stages:
        for panel in PANELS:
            key = stage, panel
            direct = costs[stage, panel, 'full']
            previous = change[key]
            pairs = [[None, None] for _ in range(8)]
            for i, row in enumerate(data.pop(key)):
                r = {k: int(v) for k, v in row.items() if k not in ('stage', 'panel')}
                j, step = divmod(i, 2)
                use = (j + step) % 2
                assert (j, step, use) == (r['trial'], r['position'], r['share'])
                assert r['count'] == counts[stage]
                assert all(r[k] == direct[k] for k in ('terms', 'singles', 'dots'))
                if use:
                    assert all(r[k] == previous[k] for k in (*reasons, 'ratio_tests'))
                else:
                    assert r['ratio_tests'] == 0
                    assert sum(previous[k] for k in reasons) == r['refresh'] == sum(r[k] for k in reasons)
                assert r['prices_ns'] + r['choose_ns'] <= r['evaluate_ns'] and r['dispose_ns'] > 0
                pairs[j][use] = r['evaluate_ns'] + r['dispose_ns']
            assert all(a and b for a, b in pairs)
            yield [phase, mode, stage, panel, previous['unchanged'] + previous['scaled'],
                   *(round(median(values)) for values in zip(*pairs)),
                   round(1_000_000 * median(b / a for a, b in pairs)), sum(b < a for a, b in pairs)]
    assert not data


def verify(inputs, phase, work, profiles, summaries, witnesses):
    fresh = phase == 'B29'
    prior = 'B28' if fresh else 'B27'
    path, old, output = inputs[phase], inputs[prior], work / phase
    initial = record(old / 'full/batches.tsv')
    final = record(path / 'full/batches.tsv')
    scope = record(path / 'roles/scope.tsv')
    native = record(path / 'roles/index.tsv')
    build = record(output / 'build.tsv')
    assert initial['best'] == final['best'] == 629
    assert build['states'] == final['live_states'] == scope['states']
    assert build['arcs'] == final['live_rules'] == scope['products']
    assert build['placements'] == scope['placements'] == build['arcs'] - build['first_grants']
    assert build['first_grants'] == initial['live_rules']
    assert build['permissions'] == scope['rights']
    assert build['index_bytes'] >= 16 * build['arcs'] + 4 * (build['states'] + 1)
    expected = dict(counts(path, fresh))
    assert len(expected) == (11 if fresh else 1)
    expected['union'] = build['permissions'], final['optimum']
    earlier = archived(old / 'roles', False)
    start = archived(path / 'roles', True)
    source = inputs['B28'].parent / 'replies'
    flow = {r.pop('stage'): r for r in rows(output / 'flow.tsv')}
    assert len(flow) == 15
    prices = key_table(output / 'prices.tsv', 'stage', 'panel', 'method')
    menus = key_table(output / 'menus.tsv', 'stage', 'panel')
    change = key_table(output / 'transfer.tsv', 'stage', 'panel')
    costs = key_table(output / 'work.tsv', 'stage', 'method')
    times = key_table(output / 'time.tsv', 'stage', 'part', 'method')
    ties, choices = (grouped(output / (s + '.tsv')) for s in ('ties', 'decisions'))
    assert len(costs) == 33 and len(menus) == 48 and len(change) == 45 and len(prices) == 93
    assert all(v['cpu_ns'] > 0 for v in times.values())
    assert len(times) == 6 + 2 * len(prices) + len(costs) + len(flow)
    parents = {}
    for stage, submitted, grants, offers in branches(path, build, fresh):
        ancestor = 'start' if stage in ('double', '128', '2048', 'union', 'base') else 'base'
        if stage == 'start':
            new = initial['optimum']
            active = build['first_grants']
        else:
            before, edges, prior_grants, previous = parents[ancestor]
            r = flow.pop(stage)
            assert r.pop('from') == ancestor
            f = {k: int(v) for k, v in r.items()}
            new, active = f['new'], f['active']
            assert f['submitted'] == submitted and f['rights'] == len(grants)
            assert f['added'] == len(grants) - prior_grants > 0
            assert f['edges'] == active - edges >= f['added']
            assert f['old'] == before < new <= final['optimum']
            assert all(0 < f[k] <= build['states'] for k in ('changed_inside', 'changed_outside'))
            if stage in expected:
                assert expected.pop(stage) == (len(grants), new)
            direct, scan = costs[stage, 'full'], costs[stage, 'scan']
            assert direct['inside'] == active and direct['outside'] == 2 * active and direct['seeds'] == 0
            assert direct['read_up'] == direct['read_down'] == scan['read_up'] == build['arcs']
            assert scan['outside'] <= 2 * scan['read_down'] <= 2 * build['arcs']
            assert scan['seeds'] == scan['inside'] + f['edges']
            if stage in ('double', '128', 'base'):
                index = costs[stage, 'indexed']
                assert index['outside'] == scan['outside'] and index['read_down'] == scan['read_down']
                assert index['seeds'] == index['inside'] + f['edges']
        snapshots = {}
        side_changes = hidden = 0
        for panel in PANELS:
            key = stage, panel
            summary = menus[key]
            live = panel == 'unpaid'
            unpaid = live_offers(offers, grants, summary) if live else None
            leads, paths = ties.pop(key, []), choices.pop(key, [])
            original = start if live and stage == 'start' else None
            snapshots[panel], distinct = decisions(panel, summary, leads, paths, unpaid, earlier, original)
            if live:
                crosses = distinct
                if stage == 'start':
                    assert distinct == native['tied_crosses'] and summary['paths'] == native['paths']
                    assert summary['tied_markets'] == native['selected_ties']
                    # Preserve the table dimensions and tamper with just one
                    # chosen name, then one tied lead. Work on copies only.
                    wrong = [dict(paths[0], lower='0'), *paths[1:]]
                    must_reject(decisions, panel, summary, leads, wrong, unpaid, earlier, original)
                    wrong = [dict(leads[0], leads='0,0/0,0'), *leads[1:]]
                    must_reject(decisions, panel, summary, wrong, paths, unpaid, earlier, original)
                if stage == 'union':
                    must_reject(live_offers, offers, set(), summary)
            if stage == 'start':
                if panel == 'ambiguous':
                    cut_control(source, prior, summary)
                continue
            side, same = refresh(previous[panel], snapshots[panel], change[key], summary,
                                 prices[stage, panel, 'full'], prices[stage, panel, 'refresh'])
            side_changes += side
            hidden += same
            if stage in ('base', 'union') and not live:
                for witness in examples(previous[panel], snapshots[panel]):
                    witnesses.append([phase, stage, panel, *witness])
            if stage == 'union' and panel == 'historical':
                wrong = dict(change[key], strict_loss=change[key]['strict_loss'] + 1)
                must_reject(refresh, previous[panel], snapshots[panel], wrong, summary,
                            prices[stage, panel, 'full'], prices[stage, panel, 'refresh'])
        if stage in ('base', 'start'):
            parents[stage] = new, active, len(grants), snapshots
        if stage == 'start':
            continue
        direct_ops = direct['inside'] + direct['outside']
        scan_ops = scan['inside'] + scan['seeds'] + scan['outside']
        local = [change[stage, p] for p in PANELS]
        summaries.append([phase, stage, crosses, direct_ops, scan_ops,
                          sum(d['unchanged'] + d['scaled'] for d in local),
                          sum(d['refresh'] for d in local), sum(d['menu_change'] for d in local),
                          sum(d['retained'] for d in local), sum(d['changed_price'] for d in local),
                          sum(d['ties_changed'] for d in local), sum(d['best_set_changed'] for d in local),
                          sum(d['ordered_changed'] for d in local), sum(d['strict_loss'] for d in local),
                          side_changes, hidden])

        def cpu(k):
            return times[stage, 'counts', k]['cpu_ns']

        def local_time(k):
            return sum(times[stage, p, k + '-' + task]['cpu_ns'] for p in PANELS for task in ('prices', 'choose'))

        full, hit = local_time('full'), local_time('refresh')
        profiles.append([phase, stage, cpu('activate'), cpu('full'), cpu('scan'),
                         cpu('indexed') if (stage, 'indexed') in costs else 0,
                         full, hit, cpu('activate') + cpu('full') + full,
                         cpu('activate') + cpu('scan') + hit,
                         cpu('activate') + cpu('scan' if stage == 'double' else 'full') + full])
    assert not expected and not choices and not ties and not flow
    print(phase, '15 updates checked,', len(start), 'original purchases,', native['paths'], 'ordered joint paths')


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--check', action='store_true')
    parser.add_argument('work', type=Path)
    parser.add_argument('results', type=Path)
    a = parser.parse_args()
    inputs = {'B27': a.results / 'larch3-A27-B27.vrbzyRru/enrichment',
              'B28': a.results / 'larch3-A28-B28.6yV6R34x/enrichment',
              'B29': a.work.parent / 'enrichment'}
    if not __debug__:
        raise RuntimeError('Verification requires Python assertions')
    profiles, summaries, witnesses = [], [], []
    for phase in ('B28', 'B29'):
        verify(inputs, phase, a.work, profiles, summaries, witnesses)
    for name in ('build', 'flow', 'work', 'prices', 'menus', 'transfer'):
        table = []
        for phase in ('B28', 'B29'):
            entries = list(rows(a.work / phase / (name + '.tsv')))
            heading = ['chart', *entries[0]]
            table.extend([phase, *r.values()] for r in entries)
        emit(a.work / ('reply-' + name + '.tsv'), heading, table, a.check)
    emit(a.work / 'reply-decisions.tsv',
         ('chart stage unpaid_crosses full_products scan_products reused rerun menu_change '
          'contacts changed_prices ties_changed best_set_changed ordered_changed strict_loss '
          'side_set_changed joint_changed_same_first').split(),
         summaries, a.check)
    emit(a.work / 'reply-times.tsv',
         ('chart stage activation_ns full_ns scan_ns indexed_ns direct_menu_ns reuse_menu_ns '
          'full_direct_ns scan_reuse_ns policy_ns').split(), profiles, a.check)
    emit(a.work / 'reply-examples.tsv',
         'chart stage panel middle kind lead0 lead1 old_action new_action old_winners new_winners'.split(),
         witnesses, a.check)
    emit(a.work / 'reply-local.tsv',
         'chart mode stage panel reused direct_median_ns shared_median_ns paired_ratio_ppm shared_wins_of_8'.split(),
         (r for phase in ('B28', 'B29') for mode in ('local', 'buffered')
          for r in local_control(a.work / phase, phase, mode)), a.check)
    emit(a.work / 'reply-sources.tsv', ('source', 'bytes', 'sha256'), digests(inputs, a.work), a.check)


if __name__ == '__main__':
    main()
