"""Reconcile B25's full radius-two replay and the nested RF-three proofs."""
from pathlib import Path
from sys import argv

from b20_distance_report import check, emit, one, records
from b24_distance_report import digest

PUB = Path(__file__).resolve().parents[2]/'publication'
PREV = PUB/'A25-B25'


def controls(out, files):
    mini = out/'regression'
    for k in ('expanded', 'envelope', 'groups', 'cached', 'shapes'):
        p, q = mini/f'{k}.tsv', mini/'group'/f'{k}.tsv'
        check(digest(p) == digest(q), 'grouped adjacent regression')
        files.extend((p, q))
    ports = one(out/'ports.tsv')
    check(ports['tuples'] == 15**5 and ports['endpoint_deltas'] == 8*15**5
          and ports['first_deltas'] == 4*15**5, 'port controls')
    check(records(mini/'shapes.tsv') == records(PREV/'d10-distance-controls.tsv')
          and one(mini/'cached.tsv')['negative_bounds'] == 0, 'changed adjacent checker')
    cases = records(out/'sankoff.tsv')
    check(len(cases) == 64 and all(int(v['case']) == i and int(v['eligible']) <= 945
          and 0 < int(v['starts']) <= 4 and 0 < int(v['expected']) == int(v['observed']) <= 629
          for i, v in enumerate(cases)), 'Sankoff controls')
    check(any(int(v['starts']) > 1 for v in cases)
          and all(any(int(v[k]) > 0 for v in cases) for k in ('open', 'closed', 'resolved'))
          and {int(v['expected']) < 629 for v in cases} == {True, False}, 'degenerate controls')
    return cases


def high_degree(path, n, total):
    states, checkpoints = [], {}
    with path.open() as stream:
        for line in stream:
            parts = line.split()
            if parts[0] == 'state':
                i, raw, reps = map(int, parts[1::2])
                check(0 <= i < n and raw > 500000 and 0 < reps <= raw,
                      'invalid high-degree record')
                states.append(dict(state=i, incoming=raw, representatives=reps))
            elif parts[0].isdigit():
                i, cache, full, neg, prices, trials = map(int, parts[::2])
                check(0 <= prices <= trials and neg == 0 and cache >= 0,
                      'invalid adjacent checkpoint')
                checkpoints[i] = full
    checkpoints[n] = total
    check(list(checkpoints) == [*range(0, n, 5000), n] and
          list(checkpoints.values()) == sorted(checkpoints.values()), 'missing adjacent checkpoint')
    check(len({s['state'] for s in states}) == len(states) and
          any(s['state'] == 279112 for s in states), 'missing high-degree state')
    for r in states:
        start = r['state']//5000*5000
        r['block_start'] = start
        end = min(start+5000, n)
        r['block_end_exclusive'] = end
        r['full_windows_in_block'] = checkpoints[end]-checkpoints[start]
    return states


def radius_two(out, files):
    full = out/'full'
    files.append(full/'adjacent.log')
    files.extend(full/f'{k}.tsv' for k in ('expanded', 'adjacent', 'shapes', 'envelope', 'groups',
                                          'paths', 'paths-summary', 'bounds', 'unresolved', 'volume'))
    expanded = one(full/'expanded.tsv')
    n = expanded['trees']
    counts = one(PREV/'b25-enrich-result.tsv')
    check(n == counts['total'] == counts['old']+counts['new'] and counts['lost'] == 0
          and counts['old'] == one(PREV/'d10-distance-coverage.tsv')['trees']
          and expanded['score'] == counts['price'] == 629
          and expanded['states'] >= expanded['compact_states'] >= expanded['spans']
          and expanded['rules'] >= expanded['compact_rules'], 'raw expansion')
    number = one(full/'volume.tsv')
    row, = records(out/'marked.tsv')
    check(row['panel'] == 'B25' and all(int(row[key]) == number[key] for key in number),
          'compact marked count')
    check(n == number['trees'] and 0 <= number['branch_vertices'] <= 147*n and
          number['adjacent'] == 8*(294*n+number['branch_vertices']) and
          number['single'] == 590*n and
          2*number['separated']+number['adjacent'] == 8*43365*n, 'wrong physical coverage')
    raw = one(full/'adjacent.tsv')
    shapes = records(full/'shapes.tsv')
    check(8*raw['windows'] == raw['orientations'] and
          raw['windows'] >= raw['class_survivors'] >= raw['full_windows'] and
          8*raw['full_windows'] >= raw['zero_bounds'] and raw['negative_bounds'] == 0,
          'unresolved adjacent pair')
    check([r['shape'] for r in shapes] == ['balanced', 'chain'], 'missing adjacent mode')
    for key, name in [('windows', 'windows'), ('class_survivors', 'class_survivors'),
                      ('full_windows', 'full'), ('zero_bounds', 'zero'), ('negative_bounds', 'negative')]:
        check(raw[key] == sum(int(r[name]) for r in shapes), 'adjacent total')
    sweep = one(full/'envelope.tsv')
    paths = one(full/'paths-summary.tsv')
    groups = records(full/'groups.tsv')
    trace = records(full/'paths.tsv')
    check(sweep['oriented'] >= sweep['passed'] == sweep['negative']+sweep['positive']+sweep['zero'],
          'loose bound partition')
    check(paths['receivers'] == sweep['negative'] == sum(int(v['count']) for v in groups) and
          paths['groups'] == sweep['groups'] == len(groups) and
          len({(v['state'], v['changed']) for v in groups}) == len(groups) and
          all(int(v['old']) >= 0 > int(v['loose']) for v in groups), 'receiver count')
    check(paths['pending'] == paths['lifted'] >= paths['kept'] >= paths['merged'] and
          paths['groups']+paths['kept']-paths['merged'] == paths['changes'] == len(trace),
          'transmission totals')
    pair = records(full/'bounds.tsv')
    check([r['shape'] for r in pair] == ['sibling', 'chain', 'fork'] and
          all(int(r['queries']) >= int(r['tested']) >= int(r['zero']) >= 0 and int(r['negative']) == 0 for r in pair)
          and not records(full/'unresolved.tsv'), 'unresolved separated pair')
    summary = dict(singles=sweep['oriented'], possible=sweep['negative'], groups=paths['groups'],
                   lifts=paths['lifted'], messages=paths['changes'],
                   pairs=sum(int(v['queries']) for v in pair),
                   evaluated=sum(int(v['tested']) for v in pair), negative=0)
    return dict(expanded=[expanded], adjacent=[raw], shapes=shapes,
                heavy=high_degree(full/'adjacent.log', expanded['states'], raw['full_windows']),
                separated=[summary], bounds=pair,
                coverage=[dict(**number, score=629, strict_at_radius_two=0)])


def radius_three(out, files):
    cuts = records(out/'cuts-selected.tsv')
    maximal = {int(r['tips']): r for r in cuts if int(r['maximal'])}
    check(sorted(maximal) == [10, 26, 34] and all(int(r['old_inside']) < int(r['full_inside'])
          and int(r['tips']) == int(r['mask'], 16).bit_count() for r in cuts), 'cut counts')
    old = one(PREV/'d10-distance-union.tsv')
    check(old['score'] == 629 and old['strict_at_radius_three'] == 0, 'prior proof')
    lookup = {(r['first'], r['second']): int(r['trees'])
              for r in records(PREV/'d10-distance-factors.tsv')}
    x, a, b, ga, gb = 'anchor', 'A', 'B', 'graft-A', 'graft-B'
    X, A, B, GA, GB = (lookup[v, v] for v in (x, a, b, ga, gb))
    check(lookup[b, a] == lookup[a, x] == lookup[ga, x] == 0
          and X+A+B+GA+GB-lookup[gb, x]-lookup[gb, b] == old['trees']
          and one(PREV/'d10-distance-rf.tsv')['best'] == 629, 'prior overlap')
    before, union = X, old['trees']
    menu = records(out/'panels.tsv')
    expected = [['34', '26', '10'], ['26-34', '10-34'], ['10-26-34']]
    check(len(menu) == sum(map(len, expected)), 'missing panel')
    proofs = []
    for step, names in enumerate(expected, 1):
        candidates = [r for r in menu if int(r['step']) == step]
        check([r['panel'] for r in candidates] == names and
              [int(r['selected']) for r in candidates] == [1]+[0]*(len(names)-1)
              and candidates == sorted(candidates, key=lambda r: (-int(r['added']), r['panel'])),
              'selection changed')
        for r in candidates:
            name = r['panel']
            files.append(out/f'panel-{name}.tsv')
            count = int(r['trees'])
            cut = maximal[int(r['tips'])]
            check(count*int(cut['old_inside']) == before*int(cut['full_inside'])
                  and int(r['with_X']) == X, 'wrong graft size')
            wa, wb = int(r['with_A']), int(r['with_B'])
            check(0 <= wa <= A and 0 <= wb <= B, 'invalid donor product')
            if '34' in name.split('-'):
                check(int(r['with_GA']) == GA and int(r['with_GB']) == GB, 'old graft missing')
                enlarged = count + A + B - wa - wb
            else:
                check(int(r['with_GA']) == wa == 0 and int(r['with_GB']) == lookup[gb, x],
                      'old graft coverage')
                enlarged = old['trees'] + count - X - wb + lookup[b, x]
            check(int(r['union']) == enlarged == union+int(r['added'])
                  and 0 < int(r['added']) <= count, 'overlap accounting')

        winner = candidates[0]
        path = out/f"{winner['panel']}-proof.tsv"
        files.append(path)
        v = one(path)
        proofs.append(v)
        check(v['tips'] == int(winner['tips']) and v['before'] == before
              and v['after'] == int(winner['trees']) > before and v['best'] == 629
              and v['closed0'] == 0 and v['inside_products'] > 0
              and (v['local_misses'] == 0 and v['local_floor'] == 629
                   or v['local_floor'] < 629 and v['local_misses'] > 0 and v['local_products'] > 0),
              'unproved contraction')
        exposed = [v[f'open{d}'] for d in range(3)]
        closed = [v[f'closed{d}'] for d in range(3)]
        depth = max([2-d for d, n in enumerate(exposed) if n] +
                    [3-d for d, n in enumerate(closed) if n] + [0])
        active = any(exposed+closed)
        miss = [v[f'miss{d}'] for d in range(3)]
        check(depth == v['depth'] and bool(v['outside_products']) == active
              and all(0 <= miss[d] <= v[f'outside{d}'] and
                      bool(v[f'outside{d}']) == (active and d <= depth) for d in range(3))
              and v['open_trials'] == sum(miss[d]*sum(exposed[:3-d]) for d in range(3))
              and v['open_trials'] >= v['remaining'] >= 0 and v['resolved'] >= v['remaining']
              and (any(closed) or v['closed_trials'] == 0), 'mixed contraction counts')
        before, union = v['after'], int(winner['union'])
    overlap = one(out/'overlap.tsv')
    new = overlap['new_since_B24']
    check(overlap['trees'] == before == overlap['common_B25'] == overlap['common_B24']+new
          and 0 <= new <= union-old['trees'], 'latest panel overlap')
    totals = dict(trees=union, previous=old['trees'], additional=union-old['trees'],
                  common_B24=union-new, new_since_B24=new, score=629, strict_at_radius_three=0)
    return dict(cuts=cuts, panels=menu, proof=proofs, overlap=[overlap], union=[totals])


def summarize(out, verify=False):
    files = [out/f'{k}.tsv' for k in ('sankoff', 'ports', 'overlap', 'marked', 'cuts-selected', 'panels')]
    outputs = dict(sankoff=controls(out, files))
    outputs.update(radius_two(out, files))
    outputs.update(radius_three(out, files))
    check(outputs['union'][0]['trees'] <= outputs['coverage'][0]['trees'], 'union too large')
    for name, rows in outputs.items():
        path = out/f'd10-distance-{name}.tsv'
        if verify:
            expected = [{k: str(v) for k, v in row.items()} for row in rows]
            check(records(path) == expected and records(PUB/'A26-B26'/path.name) == expected,
                  f'changed {name} summary')
        else:
            emit(path, rows)
        files.append(path)
    if verify:
        return
    with (out/'d10-distance-pins.sha256').open('w') as stream:
        for path in files:
            print(digest(path), ' distance/'+str(path.relative_to(out)), file=stream)


if __name__ == '__main__':
    check(argv[2:] in ([], ['--check']), 'expected DISTANCE_DIR [--check]')
    summarize(Path(argv[1]).resolve(), bool(argv[2:]))
