"""Check the full two-move receipt for a named starting population."""
from pathlib import Path
import sys
from b20_distance_report import check,one,records
from b27_distance_report import high_degree
from b28_distance_report import numbers
from b36_distance_report import PUB,write


def radius_two(out,prior=PUB,result='b35-enrich-result.tsv'):
    full = out/'full'
    expanded = one(full/'expanded.tsv')
    n = expanded['trees']
    direct, = [numbers(v, 'phase') for v in records(prior/result)
               if v['phase'] == 'direct']
    check(n == direct['total'] == direct['common']+direct['new'] and not direct['lost']
          and direct['common'] == one(prior/'d10-distance-coverage.tsv')['trees']
          and direct['score'] == expanded['score'] == 629
          and expanded['states'] >= expanded['compact_states'] == direct['states'] >= expanded['spans']
          and expanded['rules'] >= expanded['compact_rules'] == direct['products'], 'raw expansion')
    physical = one(full/'volume.tsv')
    compact, = records(out/'marked.tsv')
    check(compact['panel'] == 'all' and numbers(compact, 'panel') == physical,
          'independent branch counts disagree')
    check(n == physical['trees'] and 0 <= physical['branch_vertices'] <= 147*n
          and physical['adjacent'] == 8*(294*n+physical['branch_vertices'])
          and physical['single'] == 590*n
          and 2*physical['separated']+physical['adjacent'] == 8*43365*n, 'wrong physical coverage')

    raw = one(full/'adjacent.tsv')
    shapes = records(full/'shapes.tsv')
    check([r['shape'] for r in shapes] == ['balanced', 'chain'], 'missing adjacent mode')
    for r in shapes:
        shape = numbers(r, 'shape')
        check(shape['windows'] >= shape['class_survivors'] >= shape['full'] > 0
              and shape['hits'] >= max(shape['price_misses'], shape['full'])
              and 0 <= shape['zero'] <= 8*shape['full'] and shape['negative'] == 0,
              'unresolved adjacent shape')
    check(raw['orientations'] == 8*raw['windows'] and all(
        raw[k] == sum(int(r[j]) for r in shapes) for k, j in
        [('windows','windows'), ('class_survivors','class_survivors'), ('full_windows','full'),
         ('zero_bounds','zero'), ('negative_bounds','negative')]), 'adjacent totals')
    dimensions, = [tuple(map(int, row.split()[1::2]))
                   for row in (full/'adjacent.log').read_text().splitlines()
                   if row.startswith('profiles ') and ' domains ' in row]
    check(dimensions == (raw['profile_vectors'], raw['domains'], raw['ordered_pairs'])
          and all(0 < v <= expanded['states'] for v in dimensions[:2])
          and 0 < dimensions[2] <= dimensions[0]**2, 'profile or domain count')

    sweep = one(full/'envelope.tsv')
    raw_log = (full/'envelope.log').read_text().splitlines()
    check(len(raw_log) == 5 and raw_log[0] == 'states {states} rules {rules} peak {peak}'.format(**expanded)
          and raw_log[2:4] == ['inside edit projections complete','outside edit projections complete']
          and raw_log[4] == 'receivers {negative} groups {groups} sites {sites}'.format(**sweep),
          'incomplete exterior pass')
    many, varying = map(int, raw_log[1].split()[4::3])
    check(raw_log[1] == f'states with multiple exteriors {many} varying cells {varying}'
          and 0 < many <= expanded['states'] and many <= varying <= many*320,
          'exterior domain variation')
    expanded.update(multiple_exteriors=many, varying_cells=varying)
    paths = one(full/'paths-summary.tsv')
    groups = records(full/'groups.tsv')
    trace = records(full/'paths.tsv')
    check(sweep['oriented'] >= sweep['passed'] == sweep['positive']+sweep['zero']+sweep['negative']
          and paths['receivers'] == sweep['negative'] == sum(int(v['count']) for v in groups)
          and paths['groups'] == sweep['groups'] == len(groups)
          and len({(v['state'], v['changed']) for v in groups}) == len(groups)
          and len({s.split('=')[0] for v in groups for s in v['changed'].split(',')}) == sweep['sites']
          and all(int(v['old']) >= 0 > int(v['loose']) and int(v['count']) > 0 for v in groups),
          'first orientation partition or exterior relaxation')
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
                   sites=sweep['sites'], lifts=paths['lifted'], messages=paths['changes'],
                   pairs=sum(int(v['queries']) for v in pair),
                   evaluated=sum(int(v['tested']) for v in pair), negative=0)
    return dict(expanded=[expanded], adjacent=[raw], shapes=shapes,
                heavy=high_degree(full/'adjacent.log', expanded['states'], raw['full_windows']),
                separated=[summary], bounds=pair,
                coverage=[dict(**physical, score=629, previous=direct['common'], additional=direct['new'],
                               strict_at_radius_two=0)])

if __name__=='__main__':
    write(Path(sys.argv[2]),radius_two(Path(sys.argv[1])))
