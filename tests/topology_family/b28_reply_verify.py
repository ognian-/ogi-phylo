"""Check sealed inputs, B28 path decisions, reader distances and work ledgers."""
import argparse
import csv
import hashlib
import io
from collections import Counter, defaultdict
from itertools import combinations, groupby
from pathlib import Path


def rows(path):
    with path.open() as f:
        yield from csv.DictReader(f, delimiter='\t')


def grouped(path, key='panel'):
    result = {}
    for r in rows(path):
        k = r.pop(key)
        assert k not in result, (path, k)
        result[k] = {field: int(v) for field, v in r.items()}
    return result


def table(path, heading, entries, check):
    f = io.StringIO()
    out = csv.writer(f, delimiter='\t', lineterminator='\n')
    out.writerow(heading.split())
    out.writerows(entries)
    if check:
        assert path.read_text() == f.getvalue(), path
    else:
        path.write_text(f.getvalue())


def sources(root, work, check):
    new = work.parent / 'enrichment'
    old = root / 'larch3-A27-B27.vrbzyRru/enrichment'
    publication = Path(__file__).resolve().parents[2] / 'publication'
    files = {'founder': publication / 'strassen/d10-interfaces.tsv',
             'obs': root / 'larch3-A19-B19.eMcgLgLA/enrichment/obs.txt',
             'B26/count': root / 'larch3-A26-B26.aSa3Lwr5/enrichment/full/batches.tsv',
             'B28/donors': new / 'donors.tsv'}
    for label, base in [('B27', old), ('B28', new)]:
        for stem in ('full/restricted', 'full/batches', 'claims', 'packets',
                     'roles/trials', 'roles/buys', 'roles/prices'):
            files[label + '/' + stem] = base / (stem + '.tsv')
    digest = []
    for label, path in files.items():
        h = hashlib.sha256()
        with path.open('rb') as f:
            while block := f.read(1 << 20):
                h.update(block)
        digest.append([label, path.stat().st_size, h.hexdigest()])
    table(work / 'reply-sources.tsv', 'source bytes sha256', digest, check)


def decisions(roles, cases, actions):
    """Treat the original native prices as independent ordered menus."""
    marked = {int(r['trial']): int(r['path']) for r in rows(roles / 'buys.tsv') if r['policy'] == 'all'}
    leads = {int(r['trial']): tuple((int(r['l' + i]), int(r['u' + i])) for i in ('0','1'))
             for r in rows(roles / 'trials.tsv') if int(r['first']) >= 0}
    assert marked.keys() == leads.keys()
    tally = Counter()
    endpoints = Counter()

    def best(menu):
        high = max(menu.values())
        return high, {q for q, v in menu.items() if v == high}

    for k, entries in groupby(rows(roles / 'prices.tsv'), lambda r: int(r['trial'])):
        a, b = {}, {}
        data = list(entries)
        choice = max(data, key=lambda r: int(r['gain']))
        assert marked.pop(k) == int(choice['path'])
        for r in data:
            assert int(r['path']) == tally['paths']
            tally['paths'] += 1
            q = int(r['lower']), int(r['upper'])
            menu = [a, b][int(r['lead'])]
            assert q not in menu
            menu[q] = int(r['gain'])
        x, l = best(a)
        y, u = best(b)
        common = l & u
        # A different second may arrive at exactly the same four purchased
        # names after the two prefixes. This tests another output contract.
        if x == y:
            def portfolios(side, menu, best_set):
                rights = leads[k][side]
                return [frozenset(rights + q) for q in menu if q in best_set]
            left = portfolios(0, a, l)
            right = portfolios(1, b, u)
            overlap = set(left) & set(right)
            assert all(len(q) == 4 for q in left + right)
            endpoints[bool(common), bool(overlap)] += 1
            endpoints['first'] += left[0] == right[0]
        tally['cases'] += 1
        tally['common_paths'] += len(a.keys() & b.keys())
        tally['changed'] += sum(a[q] != b[q] for q in a.keys() & b.keys())
        tally['equal_best'] += x == y
        tally['shared_best'] += bool(common)
        tally['equal_but_disjoint'] += x == y and not common
        tally['strict_gain'] += max(x, y) > next(iter(a.values()))
        if not common:
            continue
        robust = True
        for right in set().union(*a, *b) - set().union(*leads[k]):
            tally['withdrawals'] += 1
            left = {q: v for q, v in a.items() if right not in q}
            right_menu = {q: v for q, v in b.items() if right not in q}
            hit = all(right in q for q in common)
            tally['checked'] += hit
            if not left or not right_menu:
                tally['empty'] += 1
                robust = False
            elif not (best(left)[1] & best(right_menu)[1]):
                tally['disjoint'] += 1
                robust = False
            else:
                tally['restored'] += hit
        tally['robust'] += robust
    assert not marked
    for field, count in tally.items():
        assert (cases | actions)[field] == count, (field, count)
    return [tally['equal_best'], endpoints[True,False], endpoints[False,True],
            endpoints[True,True], endpoints[False,False], endpoints['first']]


def metrics(work, root, check):
    cases = grouped(work / 'reply-cases.tsv')
    actions = grouped(work / 'reply-actions.tsv')
    costs = defaultdict(dict)
    for r in rows(work / 'reply-costs.tsv'):
        tag, method = r.pop('panel'), r.pop('method')
        assert method not in costs[tag]
        costs[tag][method] = {k: int(v) for k, v in r.items()}
    assert len(cases) == 24 and cases.keys() == actions.keys() == costs.keys()
    for tag, c in cases.items():
        a = actions[tag]
        w = costs[tag]
        assert set(w) == {'full', 'endpoint', 'forest', 'scalar', 'fused', 'positive', 'ties'}
        assert a['checked'] == a['disjoint'] + a['empty'] + a['restored']
        assert a['checked'] <= min(2 * a['shared_best'], a['withdrawals'])
        assert a['robust'] <= a['shared_best'] <= c['cases']
        assert w['endpoint']['dots'] == w['forest']['dots']
        assert w['forest']['edges'] == c['common_paths']
        assert w['scalar']['inferred'] == w['fused']['inferred'] == c['scalar_reuse']
        for name, row in w.items():
            assert row['lookups'] == row['hits'] + row['invalidated']
            if name in ('positive', 'ties'):
                assert row['bounds'] == c['paths'] - c['cases'] * (1 if name == 'positive' else 2)
            else:
                assert row['quotes'] + row['inferred'] == c['paths']
    retained = grouped(work / 'reply-retained.tsv')
    cuts = grouped(work / 'reply-cuts.tsv')
    assert set(retained).isdisjoint(cuts) and set(retained) | set(cuts) == set(cases)
    for tag, row in retained.items():
        assert row['used'] == costs[tag]['endpoint']['dots']
        assert row['used'] + row['unused'] == row['retained'] == row['invalidated']
        assert row['lookups'] == 2 * cases[tag]['paths']
    transfer, = rows(work / 'reply-transfer.tsv')
    diff = {k: int(v) for k, v in transfer.items()}
    for key, tag in [('old', 'B27-cuts'), ('new', 'B28-cuts')]:
        assert diff[key] == cuts[tag]['live_rectangles'] + cuts[tag]['dead_rectangles']
    assert diff['both_live'] <= diff['shared'] <= min(diff['old'], diff['new'])
    assert diff['increased'] + diff['decreased'] <= diff['shared']
    assert actions['B27']['equal_but_disjoint'] == 539
    assert actions['B27']['checked'] == 44274 and actions['B27']['withdrawals'] == 190474
    for r in rows(work / 'reply-time.tsv'):
        assert int(r['paths']) == cases[r['panel']]['paths']
        assert int(r['cpu_ns']) > 0 or int(r['paths']) == 0
    endpoints = []
    for panel, source in [('B27', root / 'larch3-A27-B27.vrbzyRru'), ('B28', work.parent)]:
        result = decisions(source / 'enrichment/roles', cases[panel], actions[panel])
        assert sum(result[1:5]) == result[0]
        endpoints.append([panel, *result])
    table(work / 'reply-portfolios.tsv',
          'panel equal_price reply_only portfolio_only both_choices neither ordered_same_portfolio',
          endpoints, check)


def readers(work, check):
    banks = defaultdict(list)
    for r in rows(work / 'reader-bank.tsv'):
        group = banks[r['stream'], int(r['version'])]
        assert int(r['bit']) == len(group)
        group.append(int(r['answers']))
    timings = grouped(work / 'reader-time.tsv', 'stream')
    assert len(timings) == 12
    result = []
    for r in rows(work / 'reader-counts.tsv'):
        k = r['stream']
        n = int(r['names'])
        assert n * 590 == sum(int(r[f]) for f in ('duplicate_edits', 'd0', 'd1', 'd2', 'd3plus'))
        for version, field in enumerate(('questions', 'rebuilt_questions')):
            columns = banks[k, version]
            assert len(columns) == int(r[field])
            if not columns:
                assert version == 1
                continue
            for i, j in combinations(range(n), 2):
                assert sum(((x >> i) ^ (x >> j)) & 1 for x in columns) >= 3
        t = timings[k]
        exact = min(t['binary_ns'], t['scan_ns'])

        def threshold(key):
            saving = exact - t[key]
            return t['queries'] * t['build_ns'] // saving + 1 if saving > 0 else '-'

        result.append([k, r['repeated_lookups'], threshold('blind_ns'), threshold('guarded_ns')])
    table(work / 'reader-payback.tsv', 'stream observed blind_breakeven guarded_breakeven', result, check)


if __name__ == '__main__':
    if not __debug__:
        raise RuntimeError('use Python with assertions enabled')
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--check', action='store_true')
    parser.add_argument('work', type=Path)
    parser.add_argument('root', type=Path)
    args = parser.parse_args()
    sources(args.root, args.work, args.check)
    metrics(args.work, args.root, args.check)
    readers(args.work, args.check)
    print('B28 reply, erasure and reader checks passed')
