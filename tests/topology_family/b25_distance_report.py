"""Reconcile the independent B24 full and 34-tip graft receipts."""
from pathlib import Path
from sys import argv

from b20_distance_report import check, emit, one, records
from b24_distance_report import digest

PUB = Path(__file__).resolve().parents[2]/'publication'


def controls(out, files):
    mini = out/'control'
    files.extend(mini/f'{k}.tsv' for k in ('expanded', 'plain', 'plain-shapes', 'cached', 'shapes'))
    ports = one(out/'ports.tsv')
    check(ports['tuples'] == 15**5 and ports['endpoint_deltas'] == 8*15**5
          and ports['first_deltas'] == 4*15**5, 'port controls')
    check(digest(out/'sankoff.tsv') == digest(PUB/'A23-B23/d10-distance-sankoff.tsv'),
          'Sankoff controls')
    a, b = one(mini/'plain.tsv'), one(mini/'cached.tsv')
    check(all(a[k] == b[k] for k in a.keys() & b.keys()) and b['negative_bounds'] == 0,
          'cached control totals')
    original = records(mini/'plain-shapes.tsv')
    shapes = records(mini/'shapes.tsv')
    check(len(original) == len(shapes) == 2, 'missing control shape')
    for u, v in zip(original, shapes):
        check(all(u[k] == v[k] for k in u.keys() & v.keys()) and
              0 < int(v['price_misses']) < int(v['hits']), 'cached shape')
    return shapes


def radius_two(out, files):
    full = out/'full'
    files += [full/'raw.sha256', out/'baseline.tsv.marked']
    files.extend(full/f'{k}.tsv' for k in ('expanded', 'adjacent', 'shapes', 'envelope', 'groups',
                                          'paths', 'paths-summary', 'bounds', 'unresolved', 'volume'))
    expanded = one(full/'expanded.tsv')
    n = expanded['trees']
    counts = records(PUB/'A24-B24/b24-counts.tsv')
    check([n] == [int(r['count']) for r in counts if r['arm'] == 'full']
          and expanded['score'] == 629 and expanded['states'] >= expanded['compact_states'] >= expanded['spans']
          and expanded['rules'] >= expanded['compact_rules'], 'raw expansion')
    number = one(full/'volume.tsv')
    marks = records(out/'baseline.tsv.marked')
    check([v['panel'] for v in marks] == ['B22', 'B23'], 'missing compact moments')
    previous = one(PUB/'A24-B24/d10-distance-coverage.tsv')
    for row, target in zip(marks, (previous, number)):
        check(all(int(row[key]) == target[key] for key in number), 'compact marked count')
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
    return dict(expanded=[expanded], adjacent=[raw], shapes=shapes, separated=[summary], bounds=pair,
                coverage=[dict(**number, score=629, strict_at_radius_two=0)])


def radius_three(out, files):
    selections = []
    for c in (14, 16, 22):
        name = f'2000-{c}'
        files.extend(out/f'{name}{suffix}.tsv' for suffix in ('', '-selection'))
        s = one(out/f'{name}-selection.tsv')
        check((s['denominator'], s['capacity']) == (2000, c) and 0 < s['trees']
              and 0 < s['common'] <= s['states'] and 0 <= s['fallback'] <= s['states']-297
              and s['rules'] <= c*(s['states']-297), 'selector')
        selections.append(s)
    r = one(out/'2000-22-rf.tsv')
    check(r['cap'] == 0 and r['live'] == s['states'] and r['trees'] == s['trees'] and r['rules'] == s['rules']
          and r['best'] == 629 and r['offset'] == 149 and r['last_combinations'] >= r['excluded']
          and r['nested'] >= r['nested_cut'], 'RF anchor')
    panels = grafts(out, r['trees'])
    panels['union'][0].update(score=r['best'], strict_at_radius_three=0)
    return dict(selection=selections, rf=[r], baseline=records(out/'baseline.tsv'), **panels)


def grafts(out, anchor_count):
    x, a, b, ga, gb = 'anchor', 'A', 'B', 'graft-A', 'graft-B'
    labels = [x, a, ga, b, gb]
    transfer = records(out/'transfer.tsv')
    check([row['panel'] for row in transfer] == labels, 'missing transfer')
    cells = {row['panel']: {k: int(v) for k, v in row.items() if k != 'panel'} for row in transfer}
    t = {name: cell['trees'] for name, cell in cells.items()}
    donors = records(PUB/'A24-B24/d10-distance-rf.tsv')
    check([v['panel'] for v in donors] == ['1000-10', '2000-14'] and
          all(int(v['best']) == 629 and int(v['trees']) == t[label] for label, v in zip([a, b], donors))
          and anchor_count == t[x], 'transfer premises')
    for name in (ga, gb):
        cell = cells[name]
        check(all(cell[f'missing{d}'] == 0 for d in range(3)) and cell['incumbent'] == 629 and
              cell['nested'] > 0 and cell['contexts'] == cells[x]['contexts'] and
              cell['exteriors'] == cells[x]['exteriors'], 'boundary proof')
    product = records(out/'factors.tsv')
    factors = {(v['first'], v['second']): tuple(int(v[k]) for k in ('inside', 'exteriors', 'trees'))
               for v in product}
    expected = {(u, v) for i, u in enumerate(labels) for v in labels[:i+1]}
    check(set(factors) == expected and len(product) == len(expected), 'incomplete product ledger')
    interior = {x: x, a: a, b: b, ga: a, gb: b}
    exterior = {x: x, a: a, b: b, ga: x, gb: x}

    def factor(u, v):
        return factors[u, v] if (u, v) in factors else factors[v, u]

    for (u, v), (m, e, n) in factors.items():
        check(0 <= m <= min(factors[u, u][0], factors[v, v][0]) and
              0 <= e <= min(factors[u, u][1], factors[v, v][1]) and
              m*e == n <= min(t[u], t[v]) and (u != v or n == t[u]), 'factor count')
        # A zero intersection on either side would hide any error in
        # the other factor if we checked the complete product alone.
        check(m == factor(interior[u], interior[v])[0] and
              e == factor(exterior[u], exterior[v])[1], 'inconsistent graft factors')

    def both(u, v):
        return factors[u, v][2]

    for graft, donor in ((ga, a), (gb, b)):
        check(factors[graft, x][1] == factors[graft, graft][1] == factors[x, x][1] and
              factors[graft, donor][0] == factors[graft, graft][0] == factors[donor, donor][0],
              'graft factors')
    check(both(a, x) == both(ga, x) == both(ga, a) == 0
          and all(both(u, v) == 0 for u in (b, gb) for v in (a, ga)), 'disjointness and containment')
    # B intersect anchor is contained in B intersect graft-B. All other
    # nontrivial intersections with the historical union are checked above.
    check(both(b, x) <= both(gb, b), 'inconsistent triple intersection')
    previous = one(PUB/'A24-B24/d10-distance-union.tsv')
    check(t[a]+t[b] == previous['trees'], 'prior union')
    increments = {a: t[a], b: t[b], x: t[x]-both(b, x), ga: t[ga],
                  gb: t[gb]-both(gb, x)-both(gb, b)+both(b, x)}
    union = sum(increments.values())
    check(min(increments.values()) >= 0 and
          union == t[x]+t[ga]+t[gb]-both(gb, x)+t[a]+t[b]-both(gb, b), 'union')
    # Translate B24's positional labels and compare its independent named
    # product against every pair with the anchor.
    overlap = []
    for row in records(out/'overlap.tsv'):
        name = row['panel']
        m = int(row['common_B22'])
        check(0 <= m <= int(row['common_B23']) == int(row['trees']) == t[name]
              and int(row['new_since_B22']) == t[name]-m
              and int(row['common_largest']) == both(name, x), 'full-language product')
        overlap.append(dict(panel=name, trees=t[name], common_B24=t[name], common_B23=m,
                            new_since_B23=t[name]-m, common_anchor=both(name, x),
                            added_to_union=increments[name]))
    check([v['panel'] for v in overlap] == [a, b, ga, gb, x], 'missing overlap')
    overlap.sort(key=lambda v: [a, b, x, ga, gb].index(v['panel']))
    fresh = {row['panel']: row['new_since_B23'] for row in overlap}
    cut, = records(out/'old-cut.tsv')
    check(cut['mask'] == records(PUB/'A24-B24/d10-distance-mandatory.tsv')[0]['span']
          and fresh[a] == fresh[b] == 0, 'old cut or language')
    cuts, witness = records(out/'cuts.tsv'), records(out/'witness.tsv')
    check([(v['first'], v['second']) for v in cuts] == [(b, a), (a, x), (b, x)], 'cut controls')
    for row in cuts:
        u, v = row['first'], row['second']
        span = int(row['first_span'], 16)
        paths = [z for z in witness if z['first'] == u and z['second'] == v]
        check(row['cut'] == cut['mask'] and int(row['first_tips']) == span.bit_count() and
              int(row['common_splits']) == len(paths) and
              (int(row['relaxed_root']) == 0) == bool(span), 'collapsed witness size')
        check(not span or factors[u, v][1] == 0, 'exterior despite collapsed obstruction')
        for z in paths:
            left, right = int(z['left'], 16), int(z['right'], 16)
            check(left | right == span and not left & right and
                  int(z['left_possible'])*int(z['right_possible']) == 0, 'collapsed witness split')
    # Every graft-B interior belongs to B23 at the sole state for this
    # span. Membership of graft-B in B23 depends only on the exterior.
    inside = factors[gb, gb][0]
    check(fresh[gb] % inside == 0, 'old exterior factor')
    new = fresh[x]+fresh[ga]+(inside-factors[gb, x][0])*(fresh[gb]//inside)
    check(0 <= new <= union-previous['trees'], 'new wave union')
    totals = dict(trees=union, previous=previous['trees'], additional=union-previous['trees'],
                  common_B23=union-new, new_since_B23=new)
    return dict(transfer=transfer, factors=product, overlap=overlap, union=[totals],
                cuts=cuts, witness=witness)


def summarize(out):
    files = [out/f'{k}.tsv' for k in ('sankoff', 'ports', 'overlap', 'baseline', 'old-cut',
                                     'graft-A', 'graft-B', 'factors', 'transfer', 'cuts', 'witness', '2000-22-rf')]
    outputs = dict(controls=controls(out, files))
    outputs.update(radius_two(out, files))
    outputs.update(radius_three(out, files))
    check(outputs['union'][0]['trees'] <= outputs['coverage'][0]['trees'], 'union too large')
    for name, rows in outputs.items():
        path = out/f'd10-distance-{name}.tsv'
        emit(path, rows)
        files.append(path)
    with (out/'d10-distance-pins.sha256').open('w') as stream:
        for path in files:
            print(digest(path), ' distance/'+str(path.relative_to(out)), file=stream)


if __name__ == '__main__':
    summarize(Path(argv[1]).resolve())
