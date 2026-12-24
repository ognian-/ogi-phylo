"""Reconcile B26's full two-NNI audit and optional 70-tip RF-three transfer."""
from pathlib import Path
from sys import argv

from b20_distance_report import check, emit, one, records
from b24_distance_report import digest

PUB = Path(__file__).resolve().parents[2]/'publication'
PREV = PUB/'A26-B26'


def controls(out, files):
    files.extend([out/'ports.tsv', out/'sankoff.tsv'])
    ports = one(out/'ports.tsv')
    check(ports['tuples'] == 15**5 and ports['endpoint_deltas'] == 8*15**5
          and ports['first_deltas'] == 4*15**5, 'port controls')
    cases = records(out/'sankoff.tsv')
    check(len(cases) == 64 and all(int(v['case']) == i and int(v['eligible']) <= 945
          and 0 < int(v['starts']) <= 4 and 0 < int(v['expected']) == int(v['observed']) <= 629
          and int(v['plain']) <= int(v['strong']) <= int(v['minimum']) <= int(v['expected'])
          for i, v in enumerate(cases)), 'Sankoff controls')
    check(any(int(v['starts']) > 1 for v in cases)
          and all(any(int(v[k]) > 0 for v in cases) for k in ('open', 'closed', 'resolved', 'projected'))
          and any(int(v['strong']) > int(v['plain']) for v in cases)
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
          bool(states), 'missing high-degree state')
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
    counts, = [{k: int(v) for k, v in r.items() if k != 'phase'}
               for r in records(PREV/'b26-enrich-result.tsv') if r['phase'] == 'direct']
    check(n == counts['total'] == counts['common']+counts['new'] and counts['lost'] == 0
          and counts['common'] == one(PREV/'d10-distance-coverage.tsv')['trees']
          and expanded['score'] == counts['score'] == 629
          and expanded['states'] >= expanded['compact_states'] >= expanded['spans']
          and expanded['rules'] >= expanded['compact_rules'], 'raw expansion')
    number = one(full/'volume.tsv')
    row, = records(out/'marked.tsv')
    check(row['panel'] == 'B26' and all(int(row[key]) == number[key] for key in number),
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


def small(out, files):
    prior = one(PREV/'d10-distance-union.tsv')
    start = one(PREV/'d10-distance-overlap.tsv')['trees']
    check(prior['strict_at_radius_three'] == 0 and prior['score'] == 629, 'prior transfer')
    cuts = records(out/'mandatory.tsv')
    files.append(out/'mandatory.tsv')
    check([int(r['tips']) for r in cuts if int(r['selected'])] == [17, 34], 'changed small cuts')
    check(all(int(r['tips']) == int(r['mask'], 16).bit_count()
              and (start+int(r['gain']))*int(r['old']) == start*int(r['full']) for r in cuts),
          'mandatory gain')
    proofs = []
    n = start
    for r in cuts:
        if not int(r['selected']):
            continue
        t = r['tips']
        path = out/f'{t}-proof.tsv'
        files.extend([path, out/f'panel-{t}.tsv'])
        v = one(path)
        check(v['tips'] == int(t) and v['before'] == n < v['after']
              and v['after']*int(r['old']) == n*int(r['full'])
              and v['local_floor'] == v['best'] == 629 and v['local_misses'] == 0
              and v['inside_products'] > 0 and v['outside_products'] == 0
              and all(v[f'{side}{h}'] == 0 for side in ('open', 'closed') for h in range(3)),
              'failed small transfer')
        n = v['after']
        proofs.append(v)
    return n, dict(mandatory=cuts, proof=proofs)


def shortlist(out, files):
    files.extend(out/f'{k}.tsv' for k in ('candidates', 'picks', 'active', 'gates'))
    files.append(out/'selected.txt')
    all_rows = records(out/'candidates.tsv')
    rows = records(out/'picks.tsv')
    active = records(out/'active.tsv')
    gates = records(out/'gates.tsv')
    check(len(rows) == len(active) == len(gates) == 5 and
          [int(v['limit']) for v in rows] == [26, 34, 70, 84, 167], 'missing candidate')
    check((out/'selected.txt').read_text() == ''.join(f"{r['state']} {r['image']}\n" for r in rows),
          'proposal order')
    donors = one(PUB/'A24-B24/d10-distance-union.tsv')['trees']
    for row, counts, gate in zip(rows, active, gates):
        bound = int(row['limit'])
        options = [v for v in all_rows if int(v['tips']) <= bound
                   and int(v['mandatory_state']) == (bound == 167)]
        options.sort(key=lambda v: -int(v['gain']))
        check(len(options) == int(row['options'])
              and all(row[k] == v for k, v in options[0].items()), 'wrong top gain')
        # Even if the winner overlaps both historical donors in full and
        # the runner-up misses them entirely, the order cannot change.
        check(len(options) < 2 or int(row['gain']) > int(options[1]['gain'])+donors,
              'ambiguous ranking after donor overlap')
        check(row['state'] == gate['state'] == counts['state']
              and row['image'] == counts['image'] and row['tips'] == counts['tips'] == gate['tips']
              and row['gain'] == counts['added'] == gate['added']
              and counts['after'] == gate['trees']
              and int(counts['before']) == int(row['inside'])*int(row['exterior'])
              and int(counts['after']) == int(row['full'])*int(row['exterior'])
              and int(counts['before'])+int(counts['added']) == int(counts['after']), 'splice mass')
        check((int(gate['miss']) == 0) == (int(gate['minimal_floor']) == 629)
              and (int(gate['miss']) == 0) == (int(gate['new_profiles']) > 0)
              and 0 <= int(gate['missing']) <= int(gate['support_misses'])
              <= int(gate['new_profiles'])-int(gate['literal'])
              and bool(int(gate['eligible'])) == (int(gate['miss']) == int(gate['missing']) == 0),
              'gate logic')
        files.extend(out/f"{row['state']}-{s}.tsv" for s in ('old', 'new'))
    accepted, = [v for v in gates if int(v['eligible'])]
    check(int(accepted['support_misses']) > 0, 'uninformative projection')
    return accepted, dict(picks=rows, active=active, gates=gates)


def overlap(out, files, n, accepted):
    files.append(out/'overlap.tsv')
    old = one(PREV/'d10-distance-union.tsv')
    donors = one(PUB/'A24-B24/d10-distance-union.tsv')['trees']
    rows = records(out/'overlap.tsv')
    check([r['panel'] for r in rows] == ['H', 'active', 'graft'], 'panel order')
    h, a, g = [{k: int(v) for k, v in r.items() if k != 'panel'} for r in rows]
    check(h['trees'] == h['common_H'] == n and g['trees'] == int(accepted['trees']) and
          g['trees']-a['trees'] == int(accepted['added']) and
          a['trees'] == a['common_H'] == g['common_H'], 'active intersection')
    for row in (h, a, g):
        check(row['trees'] == row['common_B26'] >= row['common_B25']
              >= row['common_A']+row['common_B'] >= 0, 'full language intersection')

    def after_donors(v):
        return v['trees']-v['common_A']-v['common_B']

    first = after_donors(h)+donors
    second = after_donors(g)-after_donors(a)
    total = first+second
    fresh = sum(sign*(v['trees']-v['common_B25']) for sign, v in [(1, h), (-1, a), (1, g)])
    check(first > old['trees'] and 0 < second <= int(accepted['added'])
          and 0 <= fresh <= total-old['trees'], 'union accounting')
    union = dict(trees=total, previous=old['trees'], additional=total-old['trees'],
                 common_B25=total-fresh, new_since_B25=fresh, small=first-old['trees'], graft=second,
                 score=629, strict_at_radius_three=0)
    return dict(overlap=rows, union=[union])


def optional(out, files, accepted):
    files.extend(out/f'{k}.tsv' for k in ('frontier', 'profiles', 'exterior', 'optional', 'mixed'))
    profiles = records(out/'profiles.tsv')
    ids = {int(v['id']) for v in profiles}
    check(ids and len(ids) == len(profiles) == len({v['words'] for v in profiles})
          and all(len(v['words'].split(',')) == 20 for v in profiles), 'profile ledger')
    counts = [0]*3
    previous = None
    for v in records(out/'exterior.tsv'):
        d = int(v['budget'])
        key = tuple(map(int, v['ports'].split(',')))
        check(0 <= d <= 2 and int(v['charge']) >= 0 and 1 <= len(key) <= 2+d
              and set(key) <= ids and list(key) == sorted(key)
              and (previous is None or previous < (d, key+(2**32-1,)*(5-len(key)))), 'wrong terminal')
        previous = d, key+(2**32-1,)*(5-len(key))
        counts[d] += 1
    layers = records(out/'frontier.tsv')
    mixed = records(out/'mixed.tsv')
    check(len(layers) == len(mixed) == 3, 'missing budget')
    for d, (row, trial) in enumerate(zip(layers, mixed)):
        f = {k: int(v) for k, v in row.items()}
        t = {k: int(v) for k, v in trial.items()}
        check(f['budget'] == t['budget'] == d and f['states'] >= f['classes'] > 0
              and f['rules'] >= f['products'] > 0 and f['work'] > 0
              and counts[d] == f['frontier'] == t['frontier'] >= f['miss'] == t['loose']
              >= t['strong'] >= 0 and f['closed'] >= f['closed_miss'] >= 0
              and (f['floor'] == 629) == (f['miss'] == 0)
              and f['closed_floor'] == 629 and f['closed_miss'] == t['closed'] == 0,
              'floor or retained stem')
    check(int(layers[0]['frontier']) == int(accepted['original_exposed'])
          and int(mixed[0]['strong']) == 0, 'original exterior')
    proof = one(out/'optional.tsv')
    check(all(proof[k] == int(accepted[k]) for k in
              ('tips', 'prior_profiles', 'new_profiles', 'literal', 'columns', 'missing'))
          and proof['missing'] == 0 and proof['after'] == int(accepted['trees'])
          and proof['after']-proof['before'] == int(accepted['added'])
          and proof['new_profiles'] > proof['literal'] and proof['columns'] > 0,
          'unmatched retained response')
    required = max([2-d for d, v in enumerate(mixed) if int(v['strong'])]+[0])
    check(proof['depth'] == required and proof['inside_products'] > 0
          and all(bool(int(v['interior_open'])) == (i <= required) for i, v in enumerate(mixed)),
          'missing interior DP')
    pairs = sum(int(v['strong'])*sum(int(w['interior_open']) for w in mixed[:3-d])
                for d, v in enumerate(mixed))
    check(proof['open_trials'] == pairs >= proof['remaining'] >= 0
          and proof['resolved'] >= proof['remaining'] and proof['closed_trials'] == 0
          and proof['best'] == 629, 'unresolved exposed response')
    return dict(frontier=layers, mixed=mixed, optional=[proof])


def radius_three(out, files):
    n, result = small(out, files)
    winner, proposals = shortlist(out, files)
    result.update(proposals)
    result.update(optional(out, files, winner))
    result.update(overlap(out, files, n, winner))
    return result


def summarize(out, verify=False):
    files = [out/'marked.tsv']
    outputs = dict(sankoff=controls(out, files))
    outputs.update(radius_two(out, files))
    outputs.update(radius_three(out, files))
    check(outputs['union'][0]['trees'] <= outputs['coverage'][0]['trees'], 'union too large')
    for name, rows in outputs.items():
        path = out/f'd10-distance-{name}.tsv'
        if verify:
            expected = [{k: str(v) for k, v in row.items()} for row in rows]
            check(records(path) == expected and records(PUB/'A27-B27'/path.name) == expected,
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
