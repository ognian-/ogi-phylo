"""Reconcile raw perturbations, exterior costs and named conditional grafts."""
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
from b29_distance_report import multiplicity, table
from b30_distance_cost import compare, tip_bound
from b30_distance_joint import audit
from b30_distance_volume import volume

PUB = Path(__file__).resolve().parents[2]/'publication'
PREV, CURRENT = PUB/'A29-B29', PUB/'A30-B30'


def radius_two(out):
    full = out/'full'
    expanded = one(full/'expanded.tsv')
    n = expanded['trees']
    direct, = [numbers(v, 'phase') for v in records(PREV/'b29-enrich-result.tsv')
               if v['phase'] == 'direct']
    check(n == direct['total'] == direct['common']+direct['new'] and not direct['lost']
          and direct['common'] == one(PREV/'d10-distance-coverage.tsv')['trees']
          and direct['score'] == expanded['score'] == 629
          and expanded['states'] >= expanded['compact_states'] == direct['states'] >= expanded['spans']
          and expanded['rules'] >= expanded['compact_rules'] == direct['products'], 'raw expansion')
    physical = one(full/'volume.tsv')
    compact, = records(out/'marked.tsv')
    check(compact['panel'] == 'B29' and numbers(compact, 'panel') == physical,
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


IMAGES = [58990,59112,99595,99596,4301,32389,325771]


def screen(out, root):
    d = root/'larch3-A29-B29.mhdFDpuN/distance'
    paths = dict(R=root/'larch3-A27-B27.vrbzyRru/distance/16995-old.tsv',
                 Y=d/'first/12842-all.tsv', V=d/'second/13233-all.tsv',
                 pre70=d/'second/5679-all.tsv', N=d/'second/17337-all.tsv')
    costs, selection, contexts, compared = {}, {}, [], []
    for tag, path in paths.items():
        menu = table(out/f'{tag}-candidates.tsv')
        cuts = []
        for image in IMAGES:
            r, = [v for v in menu.values() if v['image'] == image]
            cuts.append(r)
        selection[tag] = cuts
        occupied = 0
        for anchor in cuts[4:]:
            check(not occupied & anchor['mask'], 'intersecting inherited spans')
            occupied |= anchor['mask']
        candidates = {i for i,v in menu.items() if not v['mask'] & occupied}
        copies = multiplicity(path)
        if tag != 'V':
            chosen = table(out/f'{tag}-selected.tsv')
            check(chosen == {r['state']: r for r in cuts[:4]} and chosen.keys() <= candidates,
                  'historical pressure set')
            tested = chosen.keys()
        else:
            tested = candidates
            primary = menu
        measures = list(map(numbers,records(out/f'{tag}-costs.tsv')))
        rows = {r['state']: r for r in measures}
        check(rows.keys() == tested and len(rows) == len(measures)
              and len({v['anchor_total'] for v in measures}) == 1, 'incomplete cost comparison')
        for i,c in rows.items():
            r = menu[i]
            check(c['image'] == r['image'] and c['tips'] == r['tips']
                  and c['multiplicity'] == copies[r['mask']] and 0 < c['first'] <= c['last']
                  and c['after'] >= c['before'] == r['exterior'] and c['added_first'] == r['gain']
                  and c['added_last'] == (r['full']-r['inside'])*c['after'], 'exterior or gain')
        compared.append(dict(panel=tag, positive=len(menu), disjoint=len(candidates),
                             distinct_spans=len({menu[i]['mask'] for i in candidates}),
                             multiple=sum(copies[menu[i]['mask']] > 1 for i in candidates),
                             priced=len(rows), anchor_total=measures[0]['anchor_total']))
        for r in cuts[:4]:
            contexts.append(dict(panel=tag, **rows[r['state']]))
        costs[tag] = rows

    # Compare one-state offers at the same final three inherited volumes.
    # Span-only ranking cannot distinguish competing accepting contexts.
    base = costs['V']
    key = lambda i: (Fraction(base[i]['added_last'],base[i]['first']),-i)
    ranked = sorted(base, key=key, reverse=True)
    by_gain = sorted(base, key=lambda i:(base[i]['added_last'],-i), reverse=True)
    taken, used = [], 0
    for i in ranked:
        if not primary[i]['mask'] & used:
            used |= primary[i]['mask']
            taken.append(i)
        if len(taken) == 3:
            break
    check(ranked[:4] == by_gain[:4] and taken == [10240,16114,10330]
          and primary[ranked[2]]['mask'] & primary[taken[0]]['mask']
          and {i for i in base if primary[i]['mask'] == primary[taken[1]]['mask']} == {16114,16115},
          'changed leading replacements')
    marked = {v['state'] for v in selection['V'][:4]}
    shortlist = []
    for j,i in enumerate(ranked):
        if j < 12 or primary[i]['mask'] in {primary[k]['mask'] for k in marked}:
            shortlist.append(dict(rank=j+1, gain_rank=by_gain.index(i)+1, selected=int(i in marked),
                                  **base[i]))
    for j,r in enumerate(selection['V'][:4]):
        same = [costs[tag][selection[tag][j]['state']] for tag in ('V','pre70','N')]
        check(all(len({c[k] for c in same}) == 1 for k in ('anchor_total','after','added_last','last'))
              and same[0]['first'] < same[1]['first'] < same[2]['first'], 'changed final donor target')
    charges, bound = tip_bound(primary,base,taken)
    return paths, selection, base, dict(screen=compared, contexts=contexts, costs=shortlist,
                                       charges=charges, packing=bound)


def subsets(edges, cuts, increments, stages, minimum, costs):
    # For every subset of the four additional changes, retain the three
    # inherited changes and minimize the total raw exterior work exactly.
    best = {0: (0,())}
    for mask in range(1,1 << len(cuts)):
        options = []
        for j,r in enumerate(cuts):
            if mask >> j & 1:
                prev = mask ^ (1 << j)
                cost, order = best[prev]
                options.append((cost+edges[prev,j]['exterior'],order+(r['state'],)))
        best[mask] = min(options)
    anchor = sum(1 << j for j,r in enumerate(cuts) if r['tips'] in (20,33,70))
    check(anchor == 0b1110000, 'changed subset order')
    rows = []
    for selected in range(16):
        # The increment array is in V state bit order. It splits the full
        # population by the exact set of newly used disjoint interiors.
        total = sum(v['starts'] for i,v in enumerate(increments) if not i & ~selected)
        cost, order = best[selected | anchor]
        # Check the growth bound on every portfolio with a measured
        # joint cardinality. At a shared span group the alternatives.
        offers = {}
        for j,r in enumerate(cuts[:4]):
            if selected >> j & 1:
                gain, ratio = offers.get(r['mask'], (0,0))
                offers[r['mask']] = (gain+costs[r['state']]['added_last'],
                                     max(ratio,Fraction(r['full'],r['inside'])))
        extra = total-increments[0]['starts']
        lower = sum(g for g,_ in offers.values())
        upper = Fraction()
        for gain, ratio in sorted(offers.values(), key=lambda row:row[0]/(row[1]-1)):
            upper = upper*ratio+gain
        check(lower <= extra <= upper and (len(offers) > 1 or lower == extra == upper),
              'joint growth outside marginal bounds')
        rows.append(dict(mask=selected, additional_states=selected.bit_count(),
                         order=','.join(map(str,order)), exterior=cost, total=total,
                         additional=total-increments[0]['previous'], standalone=lower,
                         joint_gain=extra, upper=upper.numerator//upper.denominator))
    check(rows[-1]['total'] == stages[-1]['after'] and rows[-1]['exterior'] == minimum,
          'wrong subset plan')
    for r in rows:
        r['efficient'] = int(not any(s['total'] >= r['total'] and s['exterior'] <= r['exterior']
                             and (s['total'] > r['total'] or s['exterior'] < r['exterior']) for s in rows))
    return rows


def direct(path):
    proof = one(path/'literal.tsv')
    depth = max([2-d for d in range(3) if proof[f'open{d}']]
                + [3-d for d in (1,2) if proof[f'closed{d}']] + [-1])
    trial = sum(proof[f'miss{d}']*sum(proof[f'open{h}'] for h in range(3-d)) for d in range(3))
    check(proof['best'] == 629 and proof['missing'] == 0 and proof['local_floor'] <= 629
          and (proof['local_floor'] < 629) == (proof['local_products'] > 0) == (proof['local_misses'] > 0)
          and proof['inside_products'] > 0 and (proof['outside_products'] > 0) == (depth >= 0)
          and 0 <= proof['literal'] <= proof['new_profiles'] and proof['depth'] == max(0,depth),
          'incomplete three-edit interior proof')
    check(all(0 <= proof[f'miss{d}'] <= proof[f'outside{d}'] and proof[f'open{d}'] >= 0
              and proof[f'closed{d}'] >= 0 and bool(proof[f'outside{d}']) == (d <= depth)
              for d in range(3))
          and proof['open_trials'] == trial >= proof['remaining'] >= 0
          and proof['resolved'] >= proof['remaining'] and proof['closed_trials'] >= 0,
          'missing interior/exterior combinations')
    return proof


def stages(out, root, paths, selections, costs):
    directory = out/'plan'
    steps = [numbers(r,'mask') | {'mask': int(r['mask'],16)} for r in records(directory/'active.tsv')]
    order, alternatives = plan(out/'edges.tsv')
    check([r['state'] for r in steps] == [r['state'] for r in order]
          and [r['image'] for r in steps] == [v['image'] for v in order]
          and (out/'order.txt').read_text() == ''.join(f"{r['state']} {r['image']}\n" for r in order),
          'wrong proof order')
    initial = [numbers(r) for r in records(out/'edges.tsv') if r['set'] == '0']
    check([r['image'] for r in initial] == IMAGES, 'wrong disjoint candidates')
    edge = {(int(r['set']),int(r['index'])): numbers(r) for r in records(out/'edges.tsv')}
    cuts = selections['V']
    check(all(r['state'] == c['state'] for r,c in zip(initial,cuts,strict=True))
          and all(r['donor_rules'] == q['donor_rules'] for r,q in zip(order,steps,strict=True)),
          'displaced anchor or donor rule count')
    result = digest(directory/f"{steps[-1]['state']}-all.tsv")
    for route in (directory,out/'history'):
        check(digest(route/'reverse.tsv') == result
              and int((route/'reverse.count').read_text()) == steps[-1]['after'],
              'opposite order or old history changed the grammar')
    cells, increments, predicted = volume(paths,selections,steps,edge,costs)
    cooccurrence, predictors = compare(root/'larch3-A29-B29.mhdFDpuN/enrichment/full/restricted.tsv',
                                      cuts,cells,edge)
    check(predictors[-1]['actual'] == alternatives[0]['total'] and not predictors[-1]['wrong_totals'],
          'minimum order discrepancy')
    tradeoffs = subsets(edge,cuts,increments,steps,alternatives[0]['total'],costs)

    tips = observations(root/'larch3-A19-B19.eMcgLgLA/enrichment/obs.txt')
    witnesses, sites, frontier, trials = [], [], [], []
    proof_rows, interiors, physical, gates = [], [], [], []
    transferred = []
    previous = steps[0]['before']
    for j,r in enumerate(steps):
        i = r['state']
        menu, = [c for c in cuts if c['state'] == i]
        check(all(r[k] == menu[k] for k in ('state','image','tips','mask'))
              and previous == r['before'] and r['active_new']*menu['inside'] == r['active_old']*menu['full']
              and r['active_new']-r['active_old'] == r['added'] == r['after']-r['before'] > 0,
              'wrong replacement volume')
        previous = r['after']
        a, b = [directory/f'{i}-{tag}.tsv' for tag in ('old','new')]
        path = directory/str(i)
        gate = one(path/'gate.tsv')
        gates.append(dict(step=j,**gate))
        check(gate['state'] == i and gate['trees'] == r['active_new'] and gate['added'] == r['added']
              and 0 <= gate['miss'] <= gate['original_exposed'], 'incorrect original gate')
        if r['image'] in IMAGES[:4]:
            proof = direct(path)
            check(gate['minimal_floor'] < 629 and gate['eligible'] == 0 and gate['miss'] > 0,
                  'wrong rejected exterior')
            if proof['outside_products']:
                check(gate['original_exposed'] == proof['outside0'] and gate['miss'] == proof['miss0'],
                      'different original floor')
            else:
                local = list(map(numbers,records(path/'local.tsv')))
                check([v['budget'] for v in local] == [0,1,2]
                      and all(v['missing_open'] == v['missing_closed'] == 0
                              and v['old_open'] == v['new_open'] > 0
                              and v['old_closed'] == v['new_closed'] > 0
                              and v['work'] == proof['inside_products'] for v in local)
                      and local[0]['old_closed'] == proof['prior_profiles']
                      and local[0]['new_closed'] == proof['new_profiles']
                      and proof['closed_trials'] == proof['open_trials'] == 0, 'incomplete forest transfer')
                transferred.extend(dict(step=j,state=i,tips=r['tips'],**v) for v in local)
            interiors.append(dict(step=j, state=i, **proof))
        else:
            check(gate['eligible'] == 1 and gate['minimal_floor'] == 629
                  and gate['miss'] == 0 and gate['missing'] == 0, 'unlicensed graft')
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
    check(len(interiors) == 4 and len(proof_rows) == len(transferred) == 3 and sites
          and any(',' in r['domains'] for r in witnesses), 'incomplete donor pressure test')
    return dict(order=alternatives, subsets=tradeoffs, stages=physical, visits=cells, increments=increments,
                cooccurrence=cooccurrence, predictors=predictors,
                transferred=transferred, gates=gates, literal=interiors, proof=proof_rows, frontier=frontier, mixed=trials,
                donors=witnesses, domains=sites, **{'domain-checks': tiny_domains()}), predicted


def overlap(out, stages, predicted):
    history = records(out/'history.tsv')
    check([r['panel'] for r in history] == ['V','N','A','B','H','R','X','W','Z','P','reverse','reopened'],
          'historical panel order')
    n = {r['panel']: int(r['trees']) for r in history}
    for r in history:
        tag = r['panel']
        expected = 0 if tag in ('A','B') else n['R'] if tag == 'H' else n[tag]
        check(int(r['common_final']) == expected and int(r['common_B29']) == n[tag], 'history mismatch')
    saved = {r['panel']: int(r['trees']) for r in records(PREV/'d10-distance-history.tsv')}
    prev = one(PREV/'d10-distance-union.tsv')
    base, = [int(v['after']) for v in records(PREV/'d10-distance-stages.tsv') if v['state'] == '13233']
    check(all(n[k] == saved[k] for k in 'ABHRXWZP') and n['V'] == stages[0]['before'] == base
          and n['N'] == prev['final'] == saved['reverse'] and n['reverse'] == n['reopened'] == stages[-1]['after']
          and prev['score'] == 629 and prev['strict_at_radius_three'] == 0
          and prev['previous']-prev['old_replaced'] == prev['trees']-n['N'] > 0, 'old union arithmetic')
    observed = list(map(numbers,records(out/'overlap.tsv')))
    parents = list(map(numbers,records(out/'parents.tsv')))
    seen = known = n['V']
    for s, v, p, common in zip(stages,observed,parents,predicted,strict=True):
        check(all(s[k] == v[k] for k in ('step','before','after','active_old','active_new','added'))
              and v['common_B28']-seen == v['added_B28'] == v['added']-v['added_since_B28']
              and common == v['common_N'] and common-known == v['added_N'] == v['added']-v['added_union']
              and 0 <= v['added_N'] <= v['added_B28'] <= v['added'], 'missing physical intersection')
        check(s['step'] == p['step'] and s['tips'] == p['tips']
              and p['exteriors']*p['inside'] == s['active_old'] and p['exteriors']*p['full'] == s['active_new']
              and p['matched_products'] >= max(p['old_products'],p['new_products'])
              and p['old_products'] >= p['parent_states'] >= p['parent_spans'] > 0,
              'incorrect incoming parent partition')
        seen,known = v['common_B28'], common
    new = n['reverse']-n['N']
    total = prev['trees']+new
    fresh = n['reverse']-seen
    direct, = records(PREV/'b29-enrich-result.tsv')
    check(known == n['N'] and sum(v['added_union'] for v in observed) == new and 0 < fresh <= new
          and total-fresh <= int(direct['common']) and fresh <= int(direct['new'])
          and total < int(direct['total']), 'bad disjoint increment')
    union = dict(trees=total, previous=prev['trees'], additional=new, old_replaced=n['N'], final=n['reverse'],
                 common_B28=total-fresh, new_since_B28=fresh, uncertified_at_three=int(direct['total'])-total,
                 score=629, strict_at_radius_three=0)
    return dict(history=history, parents=parents, overlap=observed, union=[union])


def summarize(out, root, verify=False):
    check((out/'swapped.log').read_text() == 'B29 patch: partial donor\n'
          and (out/'nested.log').read_text() == 'B29 patch: intersecting grafts\n',
          'damaged proposal was accepted or failed for another reason')
    results = dict(sankoff=controls(out,[]))
    results.update(radius_two(out))
    paths, selections, costs, summary = screen(out,root)
    results.update(summary)
    priced, predicted = stages(out,root,paths,selections,costs)
    results.update(priced)
    results.update(audit(out,costs,selections['V'],priced['subsets']))
    results.update(overlap(out,results['stages'],predicted))
    product = one(out/'product-control.tsv')
    check(product['clean'] == product['clean_pairs'] == 2
          and product['changed'] == product['common_pairs'] == 3 and product['changed_pairs'] == 5
          and product['shared_products'] > 0
          and product['trees'] == product['self_pairs'] == results['stages'][0]['before'],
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
                    out/'plan/reverse.count', out/'history/reverse.count', out/'swapped.log', out/'nested.log'])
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
