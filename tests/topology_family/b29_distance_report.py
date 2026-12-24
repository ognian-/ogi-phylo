"""Reconcile raw perturbations, exterior costs and named conditional grafts."""
from collections import Counter
from fractions import Fraction
from pathlib import Path
from sys import argv

from b20_distance_report import check, emit, one, records
from b24_distance_report import digest
from b27_distance_report import controls, high_degree
from b28_distance_domains import domains, tiny_domains
from b28_distance_report import mixed, numbers
from b28_distance_witness import donors, observations
from b29_distance_order import plan

PUB = Path(__file__).resolve().parents[2]/'publication'
PREV, CURRENT = PUB/'A28-B28', PUB/'A29-B29'


def radius_two(out):
    full = out/'full'
    expanded = one(full/'expanded.tsv')
    n = expanded['trees']
    direct, = [numbers(v, 'phase') for v in records(PREV/'b28-enrich-result.tsv')
               if v['phase'] == 'direct']
    check(n == direct['total'] == direct['common']+direct['new'] and not direct['lost']
          and direct['common'] == one(PREV/'d10-distance-coverage.tsv')['trees']
          and direct['score'] == expanded['score'] == 629
          and expanded['states'] >= expanded['compact_states'] == direct['states'] >= expanded['spans']
          and expanded['rules'] >= expanded['compact_rules'] == direct['products'], 'raw expansion')
    physical = one(full/'volume.tsv')
    compact, = records(out/'marked.tsv')
    check(compact['panel'] == 'B28' and numbers(compact, 'panel') == physical,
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


def table(file):
    rows = records(file)
    indexed = {int(v['state']): numbers(v,'mask') | {'mask': int(v['mask'],16)} for v in rows}
    check(len(indexed) == len(rows) and all(
        v['mask'].bit_count() == v['tips'] and v['gain'] > 0 and
        (v['full']-v['inside'])*v['exterior'] == v['gain'] for v in indexed.values()),
          'invalid candidate mass')
    return indexed


def multiplicity(file):
    with file.open() as stream:
        next(stream)
        return Counter(int(line.split('\t',2)[1],16) for line in stream)


def screens(out, root):
    prior = root/'larch3-A28-B28.6yV6R34x/distance'
    panels = {'R': root/'larch3-A27-B27.vrbzyRru/distance/16995-old.tsv',
              'X': prior/'graft/47256-new.tsv', 'P': prior/'triple/9899-new.tsv'}
    inherited = {int(v['tips']): int(v['mask'],16)
                 for v in records(PREV/'d10-distance-proposals.tsv') if v['panel'] in ('graft','double')}
    check(set(inherited) == {70,33,20} and sum(inherited.values()).bit_count() == 123
          and all(n == m.bit_count() for n,m in inherited.items()),
          'inherited cut set')
    occupied = sum(inherited.values())
    controls = []
    for label, file in panels.items():
        menu = table(out/f'{label}-candidates.tsv')
        counts = multiplicity(file)
        rows = list(map(numbers, records(out/f'{label}-screen.tsv')))
        checked = {r['state']: r for r in rows}
        single = {i for i, v in menu.items() if not v['mask'] & inherited[70] and counts[v['mask']] == 1}
        check(checked.keys() == single and len(rows) == len(single) and all(
            r['tips'] == menu[i]['tips'] and r['pairs'] > 0 and 0 <= r['miss'] <= r['pairs']
            and (r['low'] == 629) == (r['miss'] == 0) for i,r in checked.items()), 'incomplete floor screen')
        disjoint = {i for i, v in menu.items() if not v['mask'] & occupied}
        passed = [i for i in single & disjoint if not checked[i]['miss']]
        top = max(passed, key=lambda i: (menu[i]['gain'],-i))
        controls.append(dict(panel=label, positive=len(menu), screened=len(single), disjoint=len(disjoint),
                             single_disjoint=len(disjoint & single), passing=len(passed), top=top,
                             image=menu[top]['image'], tips=menu[top]['tips'], gain=menu[top]['gain']))
        if label == 'R':
            base, options, original, copies = menu, disjoint, checked, counts
    measures = list(map(numbers, records(out/'costs.tsv')))
    costs = {v['state']: v for v in measures}
    check(len(costs) == len(measures) and costs.keys() == options
          and len({v['anchor_total'] for v in measures}) == 1, 'incomplete exterior comparison')
    for i, c in costs.items():
        r = base[i]
        check(c['image'] == r['image'] and c['tips'] == r['tips']
              and c['multiplicity'] == copies[r['mask']] and 0 < c['first'] <= c['last']
              and c['after'] >= c['before'] == r['exterior']
              and c['added_first'] == r['gain'] and c['added_last']*c['before'] == r['gain']*c['after'],
              'invalid exterior or gain')
    rank = lambda i: (Fraction(costs[i]['added_last'], costs[i]['first']), -i)
    by_gain = sorted(options, key=rank, reverse=True)
    by_floor = [i for i in by_gain if i in original and not original[i]['miss']]
    chosen = base[by_gain[0]]['mask']
    siblings = {i for i in options if base[i]['mask'] == chosen}
    check(by_gain[:2] == [12840,11665] and siblings == {12840,12841,12842}
          and original[11665]['miss'] > 0, 'wrong high-gain or nested intervention')
    taken = []
    for i in by_floor:
        if not base[i]['mask'] & chosen:
            taken.append(i)
            chosen |= base[i]['mask']
    check(taken == [5143,14718], 'incomplete disjoint floor choices')
    return controls, base, original, costs, by_gain, by_floor


def direct(path):
    proof = one(path/'literal.tsv')
    trial = sum(proof[f'miss{d}']*sum(proof[f'open{h}'] for h in range(3-d)) for d in range(3))
    check(proof['best'] == 629 and proof['missing'] == 0 and proof['local_floor'] < 629
          and proof['local_products'] > 0 and proof['local_misses'] > 0
          and proof['inside_products'] > 0 and proof['outside_products'] > 0
          and 0 <= proof['literal'] <= proof['new_profiles'] and proof['depth'] == 2,
          'incomplete three-edit interior proof')
    check(all(0 <= proof[f'miss{d}'] <= proof[f'outside{d}'] and proof[f'open{d}'] >= 0
              and proof[f'closed{d}'] >= 0 for d in range(3))
          and proof['open_trials'] == trial >= proof['remaining'] >= 0
          and proof['resolved'] >= proof['remaining'] and proof['closed_trials'] >= 0,
          'missing interior/exterior combinations')
    return proof


def stages(out, root, base, costs):
    from b29_distance_volume import volume

    def active(folder):
        return [numbers(r,'mask') | {'mask': int(r['mask'],16)} for r in records(folder/'active.tsv')]

    first, second, probe = out/'first', out/'second', out/'probe'
    starts, separate, next_steps = active(first), active(probe), active(second)
    check([v['state'] for v in starts] == [12840,12841,12842]
          and len(separate) == 3 and len(next_steps) == 6, 'changed panel count')
    selected = {v['mask'] for v in starts}
    check(len(selected) == 1 and len(starts) == costs[12840]['multiplicity']
          and selected.pop().bit_count() == 30, 'incomplete split span')
    for s, p in zip(starts,separate,strict=True):
        i = s['state']
        c = costs[i]
        check(all(s[k] == p[k] for k in s if k not in ('before','after'))
              and s['exterior'] == c['first'] and s['added'] == c['added_first']
              and p['before'] == starts[0]['before'] and p['after'] == p['before']+p['added']
              and all(digest(first/f'{i}-{side}.tsv') == digest(probe/f'{i}-{side}.tsv')
                      for side in ('old','new')), 'shared span changed an active context')

    wide = table(out/'wide-candidates.tsv')
    order, alternatives = plan(out/'edges.tsv')
    check([r['state'] for r in next_steps] == [r['state'] for r in order], 'wrong exterior order')
    initial = [numbers(r) for r in records(out/'edges.tsv') if r['set'] == '0']
    check([r['image'] for r in initial] == [62470,24189,112577,4301,32389,325494],
          'wrong disjoint candidates')
    edge = {(int(r['set']),int(r['index'])): numbers(r) for r in records(out/'edges.tsv')}
    cuts = [wide[r['state']] for r in initial]
    check(all(r['donor_rules'] == q['donor_rules'] for r,q in zip(order,next_steps,strict=True))
          and digest(second/'reverse.tsv') == digest(second/f"{next_steps[-1]['state']}-all.tsv")
          and int((second/'reverse.count').read_text()) == next_steps[-1]['after'],
          'opposite order changed the grammar')
    cells, increments = volume(first/'12842-all.tsv', cuts, next_steps, edge)
    check(increments[0]['starts'] == costs[12840]['anchor_total']
          + sum(costs[v['state']]['added_last'] for v in starts), 'inherited recovery')
    check(sum(v['visits'] > 0 for v in cells) == 16
          and all(v['replacements'] > 0 for v in cells)
          and {r['tips'] for r in cuts if r['mandatory_state']} == {17,70},
          'incomplete joint occupation')
    for j,r in enumerate(cuts):
        marked = sum(v['visits'] for v in cells if v['mask'] >> j & 1)
        check(marked == r['inside']*r['exterior']
              and (marked == starts[-1]['after']) == bool(r['mandatory_state']),
              'wrong visitation marginal')
    # The 21-tip cut targets its old state outside the three new 30-tip
    # interiors. The larger menu must not claim all the old contexts.
    check(cuts[0]['mask'] & starts[0]['mask'] == cuts[0]['mask']
          and cuts[0]['exterior'] < base[11665]['exterior']
          and all(cuts[0][k] == base[11665][k] for k in ('inside','full','mask','image')),
          'wrong nested 21-tip intervention')

    tips = observations(root/'larch3-A19-B19.eMcgLgLA/enrichment/obs.txt')
    witnesses, sites, frontier, trials = [], [], [], []
    proof_rows, interiors, physical, transferred = [], [], [], []
    previous = starts[0]['before']
    for j, r in enumerate(starts+next_steps):
        i = r['state']
        menu = (base if j < 3 else wide)[i]
        check(all(r[k] == menu[k] for k in ('state','image','tips','mask'))
              and previous == r['before'] and r['active_new']*menu['inside'] == r['active_old']*menu['full']
              and r['active_new']-r['active_old'] == r['added'] == r['after']-r['before'] > 0,
              'wrong replacement volume')
        previous = r['after']
        directory = probe if j < 3 else second
        a, b = [directory/f'{i}-{tag}.tsv' for tag in ('old','new')]
        path = directory/str(i)
        if r['tips'] in (21,30):
            proof = direct(path)
            interiors.append(dict(step=j, state=i, **proof))
        else:
            gate = one(path/'gate.tsv')
            check(gate['state'] == i and gate['eligible'] == 1 and gate['minimal_floor'] == 629
                  and gate['miss'] == 0 and gate['missing'] == 0, 'unlicensed graft')
            if r['tips'] in (8,17):
                local = list(map(numbers,records(path/'local.tsv')))
                check([v['budget'] for v in local] == [0,1,2]
                      and all(v['missing_open'] == v['missing_closed'] == 0
                              and v['old_open'] == v['new_open'] > 0
                              and v['old_closed'] == v['new_closed'] > 0
                              and v['work'] == local[0]['work'] > 0 for v in local)
                      and local[0]['old_closed'] == gate['prior_profiles']
                      and local[0]['new_closed'] == gate['new_profiles'], 'incomplete forest transfer')
                proof = dict(before=gate['trees']-gate['added'],after=gate['trees'],**gate)
                transferred.extend(dict(step=j,state=i,tips=r['tips'],**v) for v in local)
            else:
                layers, pairs, proof = mixed(path,gate,[])
                frontier.extend(dict(step=j, state=i, **v) for v in layers)
                trials.extend(dict(step=j, state=i, **v) for v in pairs)
                proof_rows.append(dict(step=j, state=i, **proof))
                check(layers[0]['rules'] == r['exterior'], 'exterior cost changed')
        check(proof['tips'] == r['tips'] and proof['before'] == r['active_old']
              and proof['after'] == r['active_new'], 'unpriced active slice')
        rows = donors(path,r['mask'],a,b,tips,proof)
        sites.extend(domains(str(i),a,r['mask'],tips,rows))
        witnesses.extend(dict(step=j, state=i, **{k: v for k,v in item.items() if not k.endswith('_tree')})
                         for item in rows)
        physical.append(dict(step=j, **r) | {'mask': f"{r['mask']:x}"})
    check(len(interiors) == 4 and len(proof_rows) == 3 and len(transferred) == 6 and sites
          and any(',' in r['domains'] for r in witnesses), 'incomplete donor pressure test')
    comparisons = []
    for i in [11665,5143,14718]:
        r = base[i]
        standalone, = [v['starts'] for v in increments if v['tips'] == str(r['tips'])]
        comparisons.append(dict(state=i, tips=r['tips'], before_30=costs[i]['added_last'],
                                after_30=standalone, delta=standalone-costs[i]['added_last']))
    check(comparisons[0]['delta'] < 0 and min(v['delta'] for v in comparisons[1:]) > 0,
          'stale exterior control')
    return dict(order=alternatives, stages=physical, visits=cells, increments=increments,
                contexts=comparisons, transferred=transferred,
                literal=interiors, proof=proof_rows, frontier=frontier, mixed=trials,
                donors=witnesses, domains=sites, **{'domain-checks': tiny_domains()})


def overlap(out, stages):
    history = list(records(out/'history.tsv'))
    check([r['panel'] for r in history] == ['A','B','H','R','X','W','Z','P','reverse'],
          'historical panel order')
    n = {r['panel']: int(r['trees']) for r in history}
    for r in history:
        tag = r['panel']
        expected = 0 if tag in ('A','B') else n['R'] if tag == 'H' else n[tag]
        check(int(r['common_final']) == expected and int(r['common_B28']) == n[tag], 'history mismatch')
    saved = {r['panel']: int(r['trees']) for name in ('overlap','joint')
             for r in records(PREV/f'd10-distance-{name}.tsv')}
    check(all(n[k] == saved[k] for k in 'HRXWZP') and n['R'] == stages[0]['before']
          and n['reverse'] == stages[-1]['after'], 'historical inclusions changed')
    prev = one(PREV/'d10-distance-union.tsv')
    prior = saved['X']+saved['W']-saved['S']+saved['Z']-saved['T']+saved['P']-saved['V']-saved['Q']+saved['U']
    check(prev['score'] == 629 and prev['strict_at_radius_three'] == 0 and prior < prev['trees']
          and prior == prev['larger_70']+prev['second_33']+prev['second_20']+prev['both_extra']+saved['G'],
          'previous union arithmetic')
    observed = list(map(numbers,records(out/'overlap.tsv')))
    seen = n['R']
    for s, v in zip(stages,observed,strict=True):
        check(all(s[k] == v[k] for k in ('step','before','after','active_old','active_new','added'))
              and v['common_B27']-seen == v['added_B27'] == v['added']-v['added_since_B27']
              and 0 <= v['added_B27'] <= v['added'], 'missing physical intersection')
        seen = v['common_B27']
    new = n['reverse']-prior
    total = prev['trees']+new
    fresh = n['reverse']-seen
    direct, = records(PREV/'b28-enrich-result.tsv')
    check(0 < fresh <= new and total-fresh <= int(direct['common'])
          and fresh <= int(direct['new']) and total < int(direct['total']), 'bad disjoint increment')
    union = dict(trees=total, previous=prev['trees'], additional=new, old_replaced=prior, final=n['reverse'],
                 common_B27=total-fresh, new_since_B27=fresh, uncertified_at_three=int(direct['total'])-total,
                 score=629, strict_at_radius_three=0)
    return dict(history=history, overlap=observed, union=[union])


def summarize(out, root, verify=False):
    check((out/'swapped.log').read_text() == 'B29 patch: partial donor\n'
          and (out/'nested.log').read_text() == 'B29 patch: intersecting grafts\n',
          'damaged proposal was accepted or failed for another reason')
    results = dict(sankoff=controls(out,[]))
    results.update(radius_two(out))
    screen, base, original, costs, ranked, passing = screens(out,root)
    shortlist = []
    anchors = {12840,12841,12842,11665,5143,14718}
    for j, i in enumerate(ranked):
        if j >= 10 and i not in passing[:5] and i not in anchors:
            continue
        v = costs[i]
        shortlist.append(dict(rank=j+1, state=i, image=v['image'], tips=v['tips'],
                              multiplicity=v['multiplicity'], floor=original.get(i,{}).get('low','-'),
                              first=v['first'], last=v['last'], added_first=v['added_first'],
                              added_last=v['added_last'], selected=int(i in anchors)))
    results.update(screen=screen, costs=shortlist)
    results.update(stages(out,root,base,costs))
    results.update(overlap(out,results['stages']))
    product = one(out/'product-control.tsv')
    check(product['clean'] == product['clean_pairs'] == 2
          and product['changed'] == product['common_pairs'] == 3 and product['changed_pairs'] == 5
          and product['shared_products'] > 0
          and product['trees'] == product['self_pairs'] == results['stages'][2]['after'],
          'local sharing or global ambiguity control')
    results['product-control'] = [product]
    union, coverage = results['union'][0], results['coverage'][0]
    check(union['trees']+union['uncertified_at_three'] == coverage['trees'], 'coverage gap')

    for name, rows in results.items():
        path = out/f'd10-distance-{name}.tsv'
        if verify:
            expected = [{k: str(v) for k,v in row.items()} for row in rows]
            check(records(path) == expected and records(CURRENT/path.name) == expected,
                  f'changed {name} summary')
        else:
            emit(path,rows)

    files = sorted([*out.rglob('*.tsv'), out/'full/adjacent.log', out/'full/envelope.log', out/'order.txt',
                    out/'second/reverse.count', out/'swapped.log', out/'nested.log'])
    expected = ['distance/'+str(f.relative_to(out)) for f in files]
    pins = out/'d10-distance-pins.sha256'
    if verify:
        paths = [line.split('  ',1)[1] for line in pins.read_text().splitlines()]
        check(paths == expected, 'missing, extra or reordered receipts')
    else:
        with pins.open('w') as stream:
            for path, name in zip(files,expected,strict=True):
                print(digest(path), name, sep='  ',file=stream)


if __name__ == '__main__':
    check(argv[3:] in ([], ['--check']), 'expected DISTANCE_DIR RESULTS_ROOT [--check]')
    summarize(Path(argv[1]).resolve(), Path(argv[2]).resolve(), bool(argv[3:]))
