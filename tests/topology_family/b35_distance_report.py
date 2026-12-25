"""Audit the new B34 two-move population and every B35 mixed case."""
from collections import defaultdict, Counter
from pathlib import Path
from sys import argv

from b20_distance_report import check, emit, one, records
from b24_distance_report import digest
from b27_distance_report import controls, high_degree
from b28_distance_domains import domains, tiny_domains
from b28_distance_report import mixed, numbers
from b28_distance_witness import donors, observations
from b30_distance_report import direct
from b31_distance_report import active, dictionary
from b35_distance_benchmark import synthetic, benchmark
from b35_distance_growth import stages, marked, overlap, orders, menus
from b34_distance_profiles import receipts, example, port_types, ambiguity_pairs
from b35_distance_screen import ANCHORS

PUB=Path(__file__).resolve().parents[2]/'publication'
PREV, CURRENT=PUB/'A34-B34', PUB/'A35-B35'
TIMES=('timing','timing-summary')


def radius_two(out):
    full = out/'full'
    expanded = one(full/'expanded.tsv')
    n = expanded['trees']
    direct, = [numbers(v, 'phase') for v in records(PREV/'b34-enrich-result.tsv')
               if v['phase'] == 'direct']
    check(n == direct['total'] == direct['common']+direct['new'] and not direct['lost']
          and direct['common'] == one(PREV/'d10-distance-coverage.tsv')['trees']
          and direct['score'] == expanded['score'] == 629
          and expanded['states'] >= expanded['compact_states'] == direct['states'] >= expanded['spans']
          and expanded['rules'] >= expanded['compact_rules'] == direct['products'], 'raw expansion')
    physical = one(full/'volume.tsv')
    compact, = records(out/'marked.tsv')
    check(compact['panel'] == 'B34' and numbers(compact, 'panel') == physical,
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


def components(path,old,proof,trials):
    previous = dictionary(old)
    current = dictionary(path)
    earlier = list(map(numbers,records(old/'mixed.tsv')))
    rows = []
    for d,(a,b) in enumerate(zip(previous,current,strict=True)):
        overlap = a.keys() & b.keys()
        same = sum(a[k]==b[k] for k in overlap)
        cheaper = sum(b[k]<a[k] for k in overlap)
        dearer = sum(b[k]>a[k] for k in overlap)
        check(same+cheaper+dearer==len(overlap) and len(a)==earlier[d]['frontier']
              and len(b)==trials[d]['frontier'] and proof['best']==629,'wrong terminal dictionary')
        rows.append(dict(budget=d,previous=len(a),current=len(b),same=same,cheaper=cheaper,
                         dearer=dearer,new=len(b)-len(overlap),missing=len(a)-len(overlap)))
    return rows


def repeated(out,steps):
    rows=[]
    for j,k in enumerate((7,8,9),2):
        i=steps[j]['state']
        check(steps[k]['state']==i,'wrong repeated position')
        a,b=[out/branch/str(i) for branch in ('duo','batch')]
        gates=[one(p/'gate.tsv') for p in (a,b)]
        check(all(gates[0][h]==gates[1][h] for h in gates[0] if h not in ('added','trees')),
              'changed repeated gate')
        donors=[records(p/'donors.tsv') for p in (a,b)]
        changed=0
        for u,v in zip(*donors,strict=True):
            check(all(u[h]==v[h] for h in u if not h.endswith('_tree')),'changed donor summary')
            changed+=int(u!=v)
        name='optional.tsv' if i in ANCHORS else 'literal.tsv'
        x,y=[one(p/name) for p in (a,b)]
        equal=all(x[h]==y[h] for h in x if h not in ('before','after','outside_products'))
        masks=digest(a/'conflicts.tsv')==digest(b/'conflicts.tsv')
        rows.append(dict(state=i,duo_step=j,batch_step=k,duo_rules=steps[j]['exterior'],
                         batch_rules=steps[k]['exterior'],donors=len(donors[0]),
                         changed_witnesses=changed,equal_totals=int(equal),equal_classes=int(masks)))
    return rows


def proofs(out,root,steps):
    src = root/'larch3-A34-B34.5CDG4dw9/distance'
    tips = observations(root/'larch3-A19-B19.eMcgLgLA/enrichment/obs.txt')
    result = defaultdict(list)
    by_ports=defaultdict(Counter)
    for j,r in enumerate(steps):
        directory = out/r['branch']
        i = r['state']
        key = dict(step=j,branch=r['branch'],state=i)
        a,b = [directory/f'{i}-{tag}.tsv' for tag in ('old','new')]
        path = directory/str(i)
        gate = one(path/'gate.tsv')
        result['gates'].append(dict(step=j,branch=r['branch'],**gate))
        check(gate['state']==i and gate['trees']==r['active_new'] and gate['added']==r['added']
              and 0<=gate['miss']<=gate['original_exposed'], 'incorrect original gate')
        if j==0:
            previous=one(src/'next/32415-gate.tsv')
            check(gate['trees']>previous['trees'] and gate['trees']-gate['added']==previous['trees']-previous['added']
                  and all(gate[k]==previous[k] for k in ('tips','original_exposed','minimal_floor','miss')),
                  'wrong first probe')
        if i not in ANCHORS:
            proof=direct(path)
            if proof['outside_products']:
                check(gate['original_exposed']==proof['outside0'] and gate['miss']==proof['miss0'],
                      'different original floor')
            result['literal'].append(dict(**key,**proof))
        else:
            check(gate['eligible']==1 and gate['minimal_floor']==629 and not gate['miss']
                  and not gate['missing'],'unlicensed anchor')
            layers,trials,proof = mixed(path,gate,[])
            old = src/'batch'/str((1739,9469,34608)[ANCHORS.index(i)])
            prior = old if j<5 else out/'duo'/str(i)
            compared = components(path,prior,proof,trials)
            result['proof'].append(dict(**key,**proof))
            for k,rows in (('frontier',layers),('mixed',trials),('retained',compared)):
                result[k].extend(dict(**key,**v) for v in rows)
            check(layers[0]['rules']==r['exterior'],'exterior charge changed')
            if j>=7:
                earlier=one(prior/'optional.tsv')
                check(all(proof[t]==earlier[t] for t in ('new_profiles','inside_products','depth')),
                      'different interior after the right batch')
        check(proof['tips']==r['tips'] and proof['before']==r['active_old'] and proof['after']==r['active_new'],
              'unpriced active slice')
        rows=donors(path,r['mask'],a,b,tips,proof)
        result['domains'].extend(dict(step=j,**item) for item in domains(str(i),a,r['mask'],tips,rows))
        result['donors'].extend(dict(**key,**{k:v for k,v in item.items() if not k.endswith('_tree')})
                                for item in rows)
        result['stages'].append(dict(**key,**{t:r[t] for t in ('image','tips','before','active_old',
              'active_new','after','added','exterior','donor_rules')},mask=f"{r['mask']:x}"))
        receipt,work,arities,witnesses = receipts(j,r['branch'],i,path,proof)
        result['conflicts'].append(receipt)
        result['work'].append(dict(**key,**work))
        for n,q in arities.items():
            by_ports[n].update(q)
        result['witnesses'].extend(witnesses)
    result['arity']=[dict(ports=n,**q) for n,q in sorted(by_ports.items())]
    check(len(result['literal'])==4 and len(result['proof'])==6 and result['domains']
          and any(',' in r['domains'] for r in result['donors']), 'missing proof steps')
    check(all(sum(q[k] for q in result['arity'])==sum(q[k] for q in result['conflicts'])
              for k in ('classes','cases','prices','full_prices')), 'wrong arity totals')
    result['example']=example(result['witnesses'])
    result['repeated']=repeated(out,steps)
    result['port-types']=port_types(result['witnesses'])
    result['ambiguous']=[ambiguity_pairs(v) for v in result['witnesses'] if v['joint']]
    for name in ('cases','prices'):
        check(sum(v[name] for v in result['port-types'])==
              sum(v['partial_'+name]+v['full_'+name] for v in result['conflicts']),
              'missing joint test profile')
    result['domain-checks']=tiny_domains()
    result.update(synthetic(out))
    result.update(benchmark(out,steps,result['conflicts']))
    return result


def summarize(out,root,verify=False):
    damaged = dict(nested='B35 batch: noncrossing right spans',swap='B35 batch: repeated state or mismatched span',
                   repeat='B35 batch: repeated state or mismatched span',restricted='B29 patch: intersecting grafts')
    for test,error in damaged.items():
        check((out/(test+'.log')).read_text()==error+'\n','expected rejection '+test)
    results = dict(sankoff=controls(out,[]))
    results.update(radius_two(out))
    src = root/'larch3-A34-B34.5CDG4dw9/distance'
    steps=stages(out,src)
    growth,hist=marked(out,src,steps)
    results.update(growth)
    results.update(overlap(out,steps,results['predicted']))
    results.update(orders(out,src,steps,hist))
    results.update(menus(out,src,steps))
    results.update(proofs(out,root,steps))
    product=one(out/'product-control.tsv')
    check(product['clean']==product['clean_pairs']==2 and product['changed']==product['common_pairs']==3
          and product['changed_pairs']==5 and product['shared_products']>0
          and product['trees']==product['self_pairs']==steps[6]['after'], 'ambiguity control')
    results['product-control']=[product]
    union,coverage = results['union'][0],results['coverage'][0]
    check(union['trees']+union['uncertified_at_three']==coverage['trees'], 'coverage gap')
    original=(root/'larch3-A35-B35.uaa3dHT0/distance').resolve()==out
    for name,rows in results.items():
        path = out/f'd10-distance-{name}.tsv'
        check(rows and all(v.keys()==rows[0].keys() for v in rows), 'empty or inconsistent '+name)
        if verify:
            expected = [{k:str(v) for k,v in row.items()} for row in rows]
            check(records(path)==expected, f'changed {name} summary')
            if name not in TIMES or original:
                check(records(CURRENT/path.name)==expected, f'changed {name} publication')
        else:
            emit(path,rows)

    timed = [out/f'd10-distance-{name}.tsv' for name in TIMES]
    clocks = [*out.rglob('*.clock'),*timed]
    check(len(clocks)==len(steps)+len(TIMES),'stray measurement')
    files = [*(p for p in out.rglob('*.tsv') if p not in timed),
             out/'full/adjacent.log',out/'full/envelope.log',out/'anchors.txt',out/'damaged-price.log',
             out/'control-damaged.log',*(out/(name+'.log') for name in damaged)]
    for tag,group in [('pins',files),('clocks',clocks)]:
        expected = ['distance/'+str(f.relative_to(out)) for f in sorted(group)]
        pins = out/f'd10-distance-{tag}.sha256'
        if verify:
            paths = [line.split('  ',1)[1] for line in pins.read_text().splitlines()]
            check(paths==expected,'missing, extra or reordered receipts')
            if tag=='pins' or original:
                check(pins.read_bytes()==(CURRENT/pins.name).read_bytes(),'changed '+tag)
        else:
            with pins.open('w') as stream:
                for path,name in zip(sorted(group),expected,strict=True):
                    print(digest(path),name,sep='  ',file=stream)


if __name__ == '__main__':
    check(argv[3:] in ([], ['--check']), 'expected DISTANCE_DIR RESULTS_ROOT [--check]')
    summarize(Path(argv[1]).resolve(), Path(argv[2]).resolve(), bool(argv[3:]))
