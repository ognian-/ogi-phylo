"""Reconcile the raw B27 perturbation audit, physical donors and counted grafts."""
from pathlib import Path
from sys import argv

from b20_distance_report import check, emit, one, records
from b24_distance_report import digest
from b27_distance_report import controls, high_degree

PUB = Path(__file__).resolve().parents[2]/'publication'
PREV, CURRENT = PUB/'A27-B27', PUB/'A28-B28'


def numbers(row, *skip):
    return {k: int(v) for k, v in row.items() if k not in skip}


def radius_two(out, files):
    full = out/'full'
    files.extend([out/'marked.tsv', full/'adjacent.log'])
    files.extend(full/f'{k}.tsv' for k in ('expanded', 'adjacent', 'shapes', 'envelope', 'groups',
                                          'paths', 'paths-summary', 'bounds', 'unresolved', 'volume'))
    expanded = one(full/'expanded.tsv')
    n = expanded['trees']
    counts, = [numbers(r, 'phase') for r in records(PREV/'b27-enrich-result.tsv')
               if r['phase'] == 'direct']
    check(n == counts['total'] == counts['common']+counts['new'] and counts['lost'] == 0
          and counts['common'] == one(PREV/'d10-distance-coverage.tsv')['trees']
          and expanded['score'] == counts['score'] == 629
          and expanded['states'] >= expanded['compact_states'] == counts['states'] >= expanded['spans']
          and expanded['rules'] >= expanded['compact_rules'] == counts['products'], 'raw expansion')
    physical = one(full/'volume.tsv')
    compact, = records(out/'marked.tsv')
    check(compact['panel'] == 'B27' and numbers(compact, 'panel') == physical,
          'raw and compact marked counts differ')
    check(n == physical['trees'] and 0 <= physical['branch_vertices'] <= 147*n
          and physical['adjacent'] == 8*(294*n+physical['branch_vertices'])
          and physical['single'] == 590*n
          and 2*physical['separated']+physical['adjacent'] == 8*43365*n, 'wrong physical coverage')
    raw = one(full/'adjacent.tsv')
    shapes = records(full/'shapes.tsv')
    check(8*raw['windows'] == raw['orientations'] and
          raw['windows'] >= raw['class_survivors'] >= raw['full_windows']
          and 8*raw['full_windows'] >= raw['zero_bounds'] and raw['negative_bounds'] == 0,
          'unresolved adjacent pair')
    check([r['shape'] for r in shapes] == ['balanced', 'chain'], 'missing adjacent mode')
    for r in shapes:
        shape = numbers(r, 'shape')
        check(shape['windows'] >= shape['class_survivors'] >= shape['full'] > 0
              and shape['hits'] >= max(shape['price_misses'], shape['full'])
              and 0 <= shape['zero'] <= 8*shape['full'] and shape['negative'] == 0,
              'inconsistent shape totals')
    dimensions, = [tuple(map(int, row.split()[1::2]))
                   for row in (full/'adjacent.log').read_text().splitlines()
                   if row.startswith('profiles ') and ' domains ' in row]
    check(dimensions == (raw['profile_vectors'], raw['domains'], raw['ordered_pairs'])
          and all(0 < v <= expanded['states'] for v in dimensions[:2])
          and 0 < dimensions[2] <= dimensions[0]**2, 'invalid profile or domain count')
    for key, name in [('windows', 'windows'), ('class_survivors', 'class_survivors'),
                      ('full_windows', 'full'), ('zero_bounds', 'zero'), ('negative_bounds', 'negative')]:
        check(raw[key] == sum(int(r[name]) for r in shapes), 'adjacent total')
    sweep = one(full/'envelope.tsv')
    paths = one(full/'paths-summary.tsv')
    groups = records(full/'groups.tsv')
    trace = records(full/'paths.tsv')
    check(sweep['oriented'] >= sweep['passed'] == sweep['negative']+sweep['positive']+sweep['zero'],
          'loose bound partition')
    check(paths['receivers'] == sweep['negative'] == sum(int(v['count']) for v in groups)
          and paths['groups'] == sweep['groups'] == len(groups)
          and len({(v['state'], v['changed']) for v in groups}) == len(groups)
          and len({s.split('=')[0] for v in groups for s in v['changed'].split(',')}) == sweep['sites']
          and all(int(v['old']) >= 0 > int(v['loose']) and int(v['count']) > 0 for v in groups),
          'receiver count')
    check(paths['pending'] == paths['lifted'] >= paths['kept'] >= paths['merged']
          and paths['groups']+paths['kept']-paths['merged'] == paths['changes'] == len(trace),
          'transmission totals')
    for i, t in enumerate(trace):
        prev, group, state = (int(t[k]) for k in ('prev', 'group', 'state'))
        check(int(t['id']) == i and 0 <= state < expanded['states'], 'wrong state or path order')
        if prev == 2**32-1:
            check(i == group and groups[i]['state'] == t['state'], 'invalid initial state')
        else:
            check(0 <= prev < i and trace[prev]['group'] == t['group']
                  and max(int(trace[prev]['state']), int(t['sibling'])) < state, 'invalid propagation')
    pair = records(full/'bounds.tsv')
    check([r['shape'] for r in pair] == ['sibling', 'chain', 'fork'] and
          all(int(r['queries']) >= int(r['tested']) >= int(r['zero']) >= 0
              and int(r['negative']) == 0 for r in pair)
          and not records(full/'unresolved.tsv'), 'unresolved separated pair')
    summary = dict(singles=sweep['oriented'], possible=sweep['negative'], groups=paths['groups'],
                   lifts=paths['lifted'], messages=paths['changes'],
                   pairs=sum(int(v['queries']) for v in pair),
                   evaluated=sum(int(v['tested']) for v in pair), negative=0)
    return dict(expanded=[expanded], adjacent=[raw], shapes=shapes,
                heavy=high_degree(full/'adjacent.log', expanded['states'], raw['full_windows']),
                separated=[summary], bounds=pair,
                coverage=[dict(**physical, score=629, previous=counts['common'], additional=counts['new'],
                               strict_at_radius_two=0)])


def cuts(out, prior, files):
    from collections import Counter

    def index(path):
        files.append(path)
        rows = records(path)
        table = {int(r['state']): numbers(r, 'mask') | {'mask': int(r['mask'], 16)} for r in rows}
        check(len(rows) == len(table), 'duplicate candidate')
        for r in table.values():
            check(r['mask'].bit_count() == r['tips'] and r['gain'] > 0
                  and (r['full']-r['inside'])*r['exterior'] == r['gain'], 'candidate gain')
        return table

    graft = index(out/'16995-new-candidates.tsv')
    x = graft[47256]
    earlier, = [v for v in records(PREV/'d10-distance-picks.tsv') if v['tips'] == '70']
    check(x['mask'] == int(earlier['mask'], 16) and x['mandatory_state'] == 1
          and x['inside'] == int(earlier['full']) and x['exterior'] == int(earlier['exterior']),
          'wrong 70-tip ancestor')
    check(digest(prior/'16995-new.tsv') == digest(out/'graft/47256-old.tsv'), 'changed prior panel')
    for f in ('profiles', 'exterior', 'frontier'):
        check(digest(prior/f'{f}.tsv') == digest(out/f'graft/{f}.tsv'), 'wrong borrowed frontier')
    expanded = index(out/'disjoint/candidates.tsv')
    base = index(out/'bridge/candidates.tsv')
    counts = Counter()
    with (out/'graft/47256-new.tsv').open() as stream:
        next(stream)
        for line in stream:
            counts[int(line.split('\t', 2)[1], 16)] += 1
    disjoint = {i: r for i, r in expanded.items()
                if not x['mask'] & r['mask'] and r['tips'] <= 73 and counts[r['mask']] == 1}
    files.append(out/'disjoint/screen.tsv')
    checked = [numbers(v) for v in records(out/'disjoint/screen.tsv')]
    screens = {v['state']: v for v in checked}
    check(len(screens) == len(checked) and screens.keys() == disjoint.keys(), 'incomplete cut screen')
    valid = []
    for i, r in disjoint.items():
        z = screens[i]
        check(z['tips'] == r['tips'] and z['pairs'] > 0 and 0 <= z['miss'] <= z['pairs']
              and (z['miss'] == 0) == (z['low'] == 629), 'floor screen')
        if not z['miss']:
            valid.append(r)
    top = sorted(valid, key=lambda r: (-r['gain'], r['state']))
    y = top[0]
    z = next(r for r in top if not y['mask'] & r['mask'])
    check(y['state'] == 9387 and z['state'] == 1436, 'changed eligible cuts')
    trial = []
    for n in (35, 64, 71, 73):
        options = [r for r in disjoint.values() if r['tips'] == n]
        trial.append(max(options, key=lambda r: (r['gain'], -r['state']))['state'])
    check(trial == [9397, 21322, 21617, 21582], 'wrong floor controls')
    both = index(out/'both/candidates.tsv')
    triple = index(out/'triple/candidates.tsv')
    proposals = []
    gates = {}
    for folder, table, picked in [('graft', graft, [47256]), ('disjoint', expanded, trial),
                                  ('double', expanded, [9387, 1436]), ('bridge', base, [5678, 1436]),
                                  ('both', both, [6190]), ('triple', triple, [9899])]:
        path = out/folder
        files.extend([path/'gates.tsv', path/'active.tsv'])
        active, gate = records(path/'active.tsv'), records(path/'gates.tsv')
        check(len(active) == len(gate) == len(picked), 'missing proposed splice')
        for i, a, g in zip(picked, map(numbers, active), map(numbers, gate)):
            r = table[i]
            files.extend(path/f'{i}-{tag}.tsv' for tag in ('old', 'new'))
            check(a['state'] == g['state'] == i and a['image'] == r['image']
                  and a['tips'] == g['tips'] == r['tips']
                  and a['before'] == r['inside']*r['exterior']
                  and a['after'] == r['full']*r['exterior'] == g['trees']
                  and a['after']-a['before'] == a['added'] == r['gain'] == g['added'],
                  'invalid active mass')
            if folder in ('disjoint', 'double'):
                check(screens[i]['low'] == g['minimal_floor']
                      and bool(screens[i]['miss']) == bool(g['miss']), 'rerooted floor discrepancy')
            check(bool(g['eligible']) == (not g['miss'] and not g['missing']) == (folder != 'disjoint')
                  and (g['minimal_floor'] == 629) == (g['miss'] == 0)
                  and 0 <= g['missing'] <= g['support_misses'] <= g['new_profiles']-g['literal'],
                  'failed stem gate')
            gates[folder, i] = g
            proposals.append(dict(panel=folder, image=r['image'], mask=f"{r['mask']:x}", **g))
    for k, item in [(y, base[5678]), (z, base[1436]), (y, both[6190]), (y, triple[9899])]:
        check(all(item[field] == k[field] for field in ('mask', 'inside', 'full', 'image')),
              'changed disjoint state')
    summary = dict(positive=len(expanded), screened=len(disjoint), passed=len(top),
                   refused=len(disjoint)-len(top), selected=y['state'], next_disjoint=z['state'])
    return x, y, z, gates, dict(screen=[summary], proposals=proposals)


def mixed(path, gate, files):
    files.extend(path/f'{k}.tsv' for k in ('frontier', 'profiles', 'exterior', 'optional', 'mixed', 'donors'))
    profiles = records(path/'profiles.tsv')
    ids = {int(v['id']) for v in profiles}
    check(ids and len(ids) == len(profiles) == len({v['words'] for v in profiles})
          and all(len(v['words'].split(',')) == 20 for v in profiles), 'profile ledger')
    counts = [0]*3
    previous = None
    for v in records(path/'exterior.tsv'):
        d = int(v['budget'])
        key = tuple(map(int, v['ports'].split(',')))
        padded = d, key+(2**32-1,)*(5-len(key))
        check(0 <= d <= 2 and int(v['charge']) >= 0 and 1 <= len(key) <= 2+d
              and set(key) <= ids and list(key) == sorted(key)
              and (previous is None or previous < padded), 'wrong terminal')
        previous = padded
        counts[d] += 1
    layers = list(map(numbers, records(path/'frontier.tsv')))
    trials = list(map(numbers, records(path/'mixed.tsv')))
    check(len(layers) == len(trials) == 3, 'missing budget')
    for d, (f, t) in enumerate(zip(layers, trials)):
        check(f['budget'] == t['budget'] == d and f['states'] >= f['classes'] > 0
              and f['rules'] >= f['products'] > 0 and f['work'] > 0
              and counts[d] == f['frontier'] == t['frontier'] >= f['miss'] == t['loose']
              >= t['strong'] >= 0 and f['closed'] >= f['closed_miss'] >= 0
              and (f['floor'] == 629) == (f['miss'] == 0)
              and f['closed_floor'] == 629 and f['closed_miss'] == t['closed'] == 0,
              'floor or retained stem')
    check(layers[0]['frontier'] == gate['original_exposed'] and trials[0]['strong'] == 0,
          'original exterior')
    proof = one(path/'optional.tsv')
    check(all(proof[k] == gate[k] for k in
              ('tips', 'prior_profiles', 'new_profiles', 'literal', 'columns', 'missing'))
          and proof['missing'] == 0 and proof['after'] == gate['trees']
          and proof['after']-proof['before'] == gate['added'], 'unmatched retained response')
    required = max([2-d for d, v in enumerate(trials) if v['strong']]+[0])
    check(proof['depth'] == required and proof['inside_products'] > 0
          and all(bool(v['interior_open']) == (i <= required) for i, v in enumerate(trials)),
          'missing interior DP')
    pairs = sum(v['strong']*sum(w['interior_open'] for w in trials[:3-d]) for d, v in enumerate(trials))
    check(proof['open_trials'] == pairs >= proof['remaining'] >= 0
          and proof['resolved'] >= proof['remaining'] and proof['closed_trials'] == 0
          and proof['best'] == 629, 'unresolved exposed response')
    return layers, trials, proof


def joint(out, files, proofs, y, z):
    files.append(out/'joint.tsv')
    rows = records(out/'joint.tsv')
    check([r['panel'] for r in rows] == list('MLUVQP'), 'joint panel order')
    panels = {v['panel']: numbers(v, 'panel') for v in rows}
    n = {k: v['trees'] for k, v in panels.items()}
    for tag, row in panels.items():
        check(0 <= row['common_B26'] <= row['common_B27'] == row['trees'], 'joint inclusion')
    for p, before, after in zip(proofs, 'ML', 'LP', strict=True):
        check(p['before'] == n[before] and p['after'] == n[after], 'unpriced joint panel')
    check(panels['P']['common_X'] == n['U'] and panels['P']['common_W'] == n['V']
          and panels['P']['common_Z'] == n['Q'], 'wrong simultaneous intersections')
    # The independent opposite order must emit the very same grammar.
    # Matrix determinant zero tests factorization on the common exterior.
    check(n['Q']*y['full'] == n['P']*y['inside'] and n['V']*z['full'] == n['P']*z['inside']
          and n['P']*n['U'] == n['Q']*n['V'], 'joint cut product')
    rev = out/'reverse'
    for i, active, graft, name in [(1371, 'U', 'Q', 'old'), (1417, 'V', 'P', 'new')]:
        files.extend([rev/f'{i}.tsv', rev/f'{i}-old.tsv', rev/f'{i}-new.tsv'])
        r = one(rev/f'{i}.tsv')
        check(r['state'] == i and r['image'] == z['image'] and r['before'] == n[active]
              and r['after'] == n[graft] and r['added'] == n[graft]-n[active]
              and digest(rev/f'{i}-new.tsv') == digest(out/f'triple/9899-{name}.tsv'),
              'orders disagree')
    gain = n['P']-n['V']-n['Q']+n['U']
    covered = sum(sign*panels[k]['common_B26'] for k, sign in
                  [('P', 1), ('V', -1), ('Q', -1), ('U', 1)])
    check(gain > 0 and 0 <= covered <= gain, 'wrong joint gain')
    return rows, gain, gain-covered, n['U']


def overlap(out, files, proofs, y, z):
    joint_rows, combined, novelty, shared = joint(out, files, proofs[5:], y, z)
    files.append(out/'overlap.tsv')
    rows = records(out/'overlap.tsv')
    check([r['panel'] for r in rows] == list('HRGXCJSWDKTZ'), 'panel order')
    panels = {v['panel']: numbers(v, 'panel') for v in rows}
    previous = one(PREV/'d10-distance-union.tsv')
    history = one(PUB/'A24-B24/d10-distance-union.tsv')
    check(previous['score'] == 629
          and previous['strict_at_radius_three'] == 0, 'unverified historical union')
    for tag, v in panels.items():
        check(v['trees'] == v['common_B27'] >= v['common_B26']
              >= v['common_A']+v['common_B'] >= 0 and
              (tag == 'H' or v['common_A'] == v['common_B'] == 0), 'wrong donor overlap')
    n = {k: v['trees'] for k, v in panels.items()}
    for tag in 'RGX':
        check(panels[tag]['common_H'] == n['R'], 'wrong 70-tip intersection')
    for tag in 'CJSW':
        check(panels[tag]['common_H'] == n['C'], 'wrong 33-tip intersection')
    for tag in 'DKTZ':
        check(panels[tag]['common_H'] == n['D'], 'wrong 20-tip intersection')
    check(panels['Z']['common_W'] == panels['T']['common_S'] == shared
          and panels['X']['common_W'] == n['S'] and panels['X']['common_S'] == n['S'],
          'shared new trees in two disjoint grafts')
    for p, before, after in zip(proofs[:5], 'GCJDK', 'XJWKZ', strict=True):
        check(p['before'] == n[before] and p['after'] == n[after], 'unpriced panel')
    check(n['H'] == panels['H']['common_H'] and n['G'] == panels['G']['common_B26']
          and n['H'] == panels['H']['common_B26'] and n['C'] <= n['R'] < n['G'] < n['X']
          and n['C'] <= n['S'] < n['W'] and n['S'] <= n['X']
          and n['D'] <= n['T'] < n['Z'] and n['T'] <= n['X'], 'wrong named inclusions')
    first = history['trees']+n['H']-panels['H']['common_A']-panels['H']['common_B']
    check(first+n['G']-n['R'] == previous['trees'], 'prior union not recovered')
    total = first+n['X']-n['R']+n['W']-n['S']+n['Z']-n['T']+combined
    upper = one(PREV/'d10-distance-coverage.tsv')['trees']
    full, = records(PREV/'b27-enrich-result.tsv')
    fresh = novelty+sum(sign*(n[k]-panels[k]['common_B26']) for k, sign in
                [('X', 1), ('W', 1), ('S', -1), ('Z', 1), ('T', -1)])
    gain_x = n['X']-n['G']
    gain_y = n['W']-n['S']
    gain_z = n['Z']-n['T']
    check(0 < fresh <= gain_x+gain_y+gain_z+combined == total-previous['trees']
          and total-fresh <= upper and total < int(full['total']), 'named union volume')
    union = dict(trees=total, previous=previous['trees'], additional=total-previous['trees'],
                 larger_70=gain_x, second_33=gain_y, second_20=gain_z, both_extra=combined,
                 common_B26=total-fresh, new_since_B26=fresh,
                 uncertified_at_three=int(full['total'])-total, score=629, strict_at_radius_three=0)
    return dict(overlap=rows, joint=joint_rows, union=[union])


def radius_three(out, root, files):
    from b28_distance_domains import domains, tiny_domains
    from b28_distance_witness import donors, observations

    prior = root/'larch3-A27-B27.vrbzyRru/distance'
    tips = observations(root/'larch3-A19-B19.eMcgLgLA/enrichment/obs.txt')
    x, y, z, gates, report = cuts(out, prior, files)

    def reordered(label, source):
        file = out/label/'reordered.tsv'
        files.append(file)
        row = one(file)
        check(row['state'] == x['state'] and row['eligible']
              and row['trees'] == gates[source]['trees'], 'wrong reversed graft')
        return row

    files.append(out/'local.tsv')
    local = list(map(numbers, records(out/'local.tsv')))
    check([r['budget'] for r in local] == [0, 1, 2]
          and local[0]['old_closed'] == local[0]['new_closed'] == gates['double', z['state']]['new_profiles']
          and local[0]['missing_closed'] == 0 < local[0]['missing_open']
          and local[1]['missing_closed'] > 0
          and all(0 <= r[f'missing_{s}'] <= r[f'new_{s}'] and r['work'] > 0
                  for r in local for s in ('open', 'closed')), 'degenerate 20-tip transfer control')
    passes = [('graft', x, gates['graft', 47256], prior/'16995-new.tsv', out/'graft/47256-new.tsv'),
              ('bridge', y, gates['bridge', 5678], out/'bridge/5678-old.tsv', out/'bridge/5678-new.tsv'),
              ('double', x, reordered('double', ('double', 9387)), out/'bridge/5678-new.tsv', out/'double/9387-new.tsv'),
              ('first20', z, gates['bridge', 1436], out/'bridge/1436-old.tsv', out/'bridge/1436-new.tsv'),
              ('last20', x, reordered('last20', ('double', 1436)), out/'bridge/1436-new.tsv', out/'double/1436-new.tsv'),
              ('both', y, gates['both', 6190], out/'both/6190-old.tsv', out/'both/6190-new.tsv'),
              ('triple', x, reordered('triple', ('triple', 9899)), out/'both/6190-new.tsv', out/'triple/9899-new.tsv')]
    frontiers, trials, proofs, witnesses, sites = [], [], [], [], []
    for label, cut, gate, a, b in passes:
        layers, pairs, proof = mixed(out/label, gate, files)
        proofs.append(dict(panel=label, **proof))
        frontiers.extend(dict(panel=label, **v) for v in layers)
        trials.extend(dict(panel=label, **v) for v in pairs)
        rows = donors(out/label, cut['mask'], a, b, tips, proof)
        sites.extend(domains(label, a, cut['mask'], tips, rows))
        for row in rows:
            witnesses.append(dict(panel=label, **{k: v for k, v in row.items() if not k.endswith('_tree')}))
    check(any(',' in v['domains'] for v in witnesses), 'no joint donor challenge')
    report.update(frontier=frontiers, mixed=trials, proof=proofs, donors=witnesses, local=local,
                  domains=sites, **{'domain-checks': tiny_domains()})
    report.update(overlap(out, files, proofs, y, z))
    return report


def summarize(out, root, verify=False):
    files = []
    results = dict(sankoff=controls(out, files))
    results.update(radius_two(out, files))
    results.update(radius_three(out, root, files))
    union, coverage = results['union'][0], results['coverage'][0]
    check(union['trees']+union['uncertified_at_three'] == coverage['trees'], 'coverage gap')
    for name, rows in results.items():
        path = out/f'd10-distance-{name}.tsv'
        if verify:
            expected = [{k: str(v) for k, v in row.items()} for row in rows]
            check(records(path) == expected and records(CURRENT/path.name) == expected,
                  f'changed {name} summary')
        else:
            emit(path, rows)
        files.append(path)
    check(len(files) == len(set(files)), 'duplicate receipt')
    pins = out/'d10-distance-pins.sha256'
    if verify:
        paths = [line.split('  ', 1)[1] for line in pins.read_text().splitlines()]
        check(paths == ['distance/'+str(f.relative_to(out)) for f in files], 'pin set')
    else:
        with pins.open('w') as stream:
            for path in files:
                print(digest(path), ' distance/'+str(path.relative_to(out)), file=stream)


if __name__ == '__main__':
    check(argv[3:] in ([], ['--check']), 'expected DISTANCE_DIR RESULTS_ROOT [--check]')
    summarize(Path(argv[1]).resolve(), Path(argv[2]).resolve(), bool(argv[3:]))
