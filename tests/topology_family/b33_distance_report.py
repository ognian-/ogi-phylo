"""Check raw two-move coverage and all thirteen conditional certificates."""
from collections import defaultdict
from itertools import combinations
from pathlib import Path
from sys import argv

from b20_distance_report import check, emit, one, records
from b24_distance_report import digest
from b27_distance_report import controls, high_degree
from b28_distance_domains import domains, tiny_domains
from b28_distance_report import mixed, numbers
from b28_distance_witness import donors, observations
from b30_distance_report import direct
from b31_distance_report import active, reuse
from b33_distance_growth import growth, stages
from b33_distance_order import forecast
from b33_distance_residual import residual

PUB = Path(__file__).resolve().parents[2]/'publication'
PREV, CURRENT = PUB/'A32-B32', PUB/'A33-B33'


def radius_two(out):
    full = out/'full'
    expanded = one(full/'expanded.tsv')
    n = expanded['trees']
    direct, = [numbers(v, 'phase') for v in records(PREV/'b32-enrich-result.tsv')
               if v['phase'] == 'direct']
    check(n == direct['total'] == direct['common']+direct['new'] and not direct['lost']
          and direct['common'] == one(PREV/'d10-distance-coverage.tsv')['trees']
          and direct['score'] == expanded['score'] == 629
          and expanded['states'] >= expanded['compact_states'] == direct['states'] >= expanded['spans']
          and expanded['rules'] >= expanded['compact_rules'] == direct['products'], 'raw expansion')
    physical = one(full/'volume.tsv')
    compact, = records(out/'marked.tsv')
    check(compact['panel'] == 'B32' and numbers(compact, 'panel') == physical,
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


def proofs(out,root,steps):
    src = root/'larch3-A32-B32.KvjqtxmH/distance'
    tips = observations(root/'larch3-A19-B19.eMcgLgLA/enrichment/obs.txt')
    result = defaultdict(list)
    for j,r in enumerate(steps):
        directory = out/'batch'
        i = r['state']
        a,b = [directory/f'{i}-{tag}.tsv' for tag in ('old','new')]
        path = (out/'probe' if j<6 else directory)/str(i)
        gate = one(path/'gate.tsv')
        result['gates'].append(dict(step=j,**gate))
        check(gate['state']==i and gate['trees']==r['active_new'] and gate['added']==r['added']
              and 0<=gate['miss']<=gate['original_exposed'], 'incorrect original gate')
        if j<6:
            check(gate==one(src/f'next/{i}/gate.tsv') and gate['minimal_floor']<629 and not gate['eligible'],
                  'previous probe gate changed')
        if j<10:
            proof = direct(path)
            if proof['outside_products']:
                check(gate['original_exposed']==proof['outside0'] and gate['miss']==proof['miss0'],
                      'different original floor')
            result['literal'].append(dict(step=j,state=i,**proof))
        else:
            check(gate['eligible']==1 and gate['minimal_floor']==629 and not gate['miss']
                  and not gate['missing'],'unlicensed anchor')
            layers,trials,proof = mixed(path,gate,[])
            old = src/'plan'/str(i)
            shared,cells = reuse(old,path,proof,trials)
            check(all(v['same']==v['previous']==v['current'] for v in shared)
                  and all(v['old_exterior']==v['new_exterior']==v['transferred_exterior'] for v in cells),
                  'terminal exterior dictionary changed')
            result['proof'].append(dict(step=j,state=i,**proof))
            for key,rows in (('frontier',layers),('mixed',trials),('retained',shared),('reuse',cells)):
                result[key].extend(dict(step=j,state=i,**v) for v in rows)
            check(layers[0]['rules']==r['exterior'],'exterior charge changed')
            changes = records(path/'changed.tsv')
            check(all(v['side'] in ('old','fresh') and int(v['budget']) in (0,1,2)
                      and all(len(p)==320 and int(p,16)>0 for p in v['profiles'].split(','))
                      and (v['other_price']=='-' or int(v['other_price'])>int(v['price'])) for v in changes),
                  'invalid signature exception')
            for c in cells:
                if c['outer_budget']:
                    continue
                rows = [v for v in changes if int(v['budget'])==c['inner_budget']]
                added = sum(v['side']=='fresh' for v in rows)
                removed = sum(v['side']=='old' for v in rows)
                check(added==c['new_interior']-c['transferred_interior']
                      and added==len({v['profiles'] for v in rows if v['side']=='fresh'})
                      and removed==len({v['profiles'] for v in rows if v['side']=='old'})
                      and c['new_interior']-c['old_interior']==sum(
                         (1 if v['side']=='fresh' else -1) for v in rows if v['other_price']=='-'),
                      'wrong interior differences')
                result['changes'].append(dict(state=i,budget=c['inner_budget'],old=c['old_interior'],
                    new=c['new_interior'],covered=c['transferred_interior'],added=added,removed=removed,
                    repriced=sum(v['other_price']!='-' for v in rows)))
            summary,details = residual(path,i,tips,r['mask'],cells)
            check(sum(1 if v['side']=='fresh' else -1 for v in details)
                  ==proof['remaining']-one(old/'optional.tsv')['remaining'],'mixed survivor difference')
            result['incremental'].extend(summary)
            result['resolutions'].extend(details)
        check(proof['tips']==r['tips'] and proof['before']==r['active_old'] and proof['after']==r['active_new'],
              'unpriced active slice')
        rows = donors(path,r['mask'],a,b,tips,proof)
        result['domains'].extend(domains(str(i),a,r['mask'],tips,rows))
        result['donors'].extend(dict(step=j,state=i,**{k:v for k,v in item.items() if not k.endswith('_tree')})
                                for item in rows)
        result['stages'].append(dict(step=j,**r) | {'mask':f"{r['mask']:x}"})
    check(len(result['literal'])==10 and len(result['proof'])==3 and result['domains']
          and any(',' in r['domains'] for r in result['donors']), 'missing proof steps')
    result['domain-checks']=tiny_domains()
    return result


def overlap(out,src,steps,predicted,plans):
    history = records(out/'history.tsv')
    names = ['A','B','H','R','X','W','Z','P','N','M','D31','D','E','fixed','nine','G']
    check([r['panel'] for r in history]==names, 'missing comparison')
    n = {r['panel']:int(r['trees']) for r in history}
    saved = {v['panel']:int(v['trees']) for v in records(PREV/'d10-distance-history.tsv')}
    previous = one(PREV/'d10-distance-union.tsv')
    forecast = records(PREV/'d10-distance-reopened.tsv')[-1]
    check(all(n[k]==saved[k] for k in 'ABHRXWZPNM') and n['D31']==saved['D']
          and n['D']==previous['final']==saved['priced'] and n['E']==int(forecast['trees'])
          and n['fixed']==saved['full'] and n['nine']==saved['nine'] and n['G']==steps[-1]['after']
          and steps[0]['before']==saved['batch'] and previous['score']==629
          and not previous['strict_at_radius_three'] and previous['trees']>n['D'], 'old accounting')
    before = int(forecast['common_fixed'])
    for row in history:
        name = row['panel']
        expected = 0 if name in ('A','B') else n['R'] if name=='H' else before if name=='fixed' else n[name]
        old = n['E'] if name=='G' else n[name]
        check(int(row['common_final'])==expected and int(row['common_B32'])==n[name]
              and int(row['common_B31'])==old and int(row['common_D'])==min(n['D'],expected),
              'wrong historical inclusion')
    parents = list(map(numbers,records(out/'parents.tsv')))
    initial = [v for v in parents if not v['mode']]
    observed = list(map(numbers,records(out/'overlap.tsv')))
    seen = known = steps[0]['before']
    for j,(s,v,p,q) in enumerate(zip(steps,observed,initial,predicted,strict=True)):
        check(all(s[k]==v[k] for k in ('before','after','active_old','active_new','added'))
              and v['common_B31']-seen==v['added_B31']==v['added']-v['added_since_B31']
              and v['common_D']-known==v['added_D']==v['added']-v['added_union']
              and all(v[k]==value for k,value in q.items())
              and v['common_nine']<=v['common_fixed']<=v['common_E']
              and 0<=v['added_D']<=v['added_B31']<=v['added'], 'incorrect prior intersection')
        check(j==v['step']==p['step'] and s['tips']==p['tips']
              and p['exteriors']==p['updated'] and p['before']==s['active_old'] and p['after']==s['active_new']
              and p['matched_products']>=max(p['old_products'],p['new_products']), 'incorrect active comparison')
        seen,known = v['common_B31'],v['common_D']
    for p in parents:
        check(p['exteriors']*p['inside']==p['before'] and p['updated']*p['full']==p['after']
              and p['old_products']>=p['parent_states']>=p['parent_spans']>0, 'incorrect parent partition')
    extra = [v for v in parents if v['mode']]
    aliases = list(map(numbers,records(out/'aliases.tsv')))
    check([(v['left'],v['right']) for v in aliases]==[(i,j) for j in range(6,10) for i in range(6,j)]
          and all(v['old_old']==v['new_new']==v['old_new']==v['new_old']==0 for v in aliases)
          and [(p['step'],p['mode']) for p in extra]==[(j,m) for j in range(6,10) for m in (1,2)],
          'incomplete alias checks')
    probe = []
    for j in range(6,10):
        s = steps[j]
        p,q = [r for r in extra if r['step']==j]
        i = s['state']
        old, = active(src/f'next/{i}')
        check(p['before']==old['active_old'] and p['after']==s['active_old'] and p['inside']==p['full']
              and q['before']==old['active_new'] and q['after']==s['active_new'] and q['inside']<q['full']
              and p['exteriors']==q['exteriors']<p['updated']==q['updated'] and old['exterior']<s['exterior'],
              'stale alias price')
        probe.append(dict(state=i,old=old['exterior'],current=s['exterior'],previous=p['exteriors'],
                          updated=p['updated'],prior_image=q['inside'],image=q['full']))
    fresh = n['G']-seen
    addition = n['G']-n['D']
    total = previous['trees']+addition
    direct, = [v for v in records(PREV/'b32-enrich-result.tsv') if v['phase']=='direct']
    check(known==n['D'] and seen==n['E'] and observed[-1]['common_fixed']==before
          and sum(v['added_union'] for v in observed)==addition and 0<fresh<=addition
          and total-fresh<=int(direct['common']) and fresh<=int(direct['new']) and total<int(direct['total']),
          'incorrect total')
    union = dict(trees=total,previous=previous['trees'],additional=addition,old_replaced=n['D'],final=n['G'],
                 common_B31=total-fresh,new_since_B31=fresh,uncertified_at_three=int(direct['total'])-total,
                 score=629,strict_at_radius_three=0)
    anchor, = [p for p in plans if p['panel']=='anchors']
    parts = [('already_priced',n['D']),('old_five',n['nine']-n['D']),('old_fixed_other',before-n['nine']),
             ('old_reopened_only',n['E']-before),('fresh_anchors',anchor['trees']-n['D']),
             ('fresh_other',fresh-anchor['trees']+n['D'])]
    check(min(v for k,v in parts)>0 and sum(v for k,v in parts)==n['G'], 'wrong partition')
    partition = [dict(part=k,trees=v,additional=v if j else 0) for j,(k,v) in enumerate(parts)]
    return dict(history=history,parents=parents,overlap=observed,aliases=aliases,updated=probe,
                partition=partition,union=[union])


def future(out,summary,steps):
    directory = out/'next'
    costs = {v['state']:v for v in map(numbers,records(out/'V-costs.tsv'))}
    rows = []
    for i,r in zip((29645,33903),active(directory),strict=True):
        gate = one(directory/f'{i}-gate.tsv')
        c = costs[i]
        check(r['state']==gate['state']==i and r['image']==c['image'] and r['before']==steps[9]['after']
              and r['active_new']==gate['trees'] and r['active_new']-r['active_old']==gate['added']
              and r['added']==c['added_first']==gate['added'] and r['exterior']==c['first']
              and gate['eligible']==int(not gate['miss'] and not gate['missing'])
              and 0<=gate['miss']<=gate['original_exposed'], 'incorrect next gate')
        rows.append(dict(image=r['image'],exterior=c['first'],gain=c['added_last'],**gate))
    pair, = [v for v in summary if v['panel']=='pair']
    check(sum(v['gain'] for v in rows)+steps[-1]['after']+pair['interaction']==pair['trees'],
          'different pair contribution')
    return rows


def comparison(out,plans):
    sizes = {v['panel']:v for v in plans}
    pairs = list(combinations(('K-optimum','V-optimum','mapped','pair','small'),2))
    result = []
    for (a,b),v in zip(pairs,records(out/'comparison.tsv'),strict=True):
        x,y = sizes[a],sizes[b]
        r = numbers(v,'first','second')
        nested = (a,b) in (('K-optimum','V-optimum'), ('pair','small'))
        check((v['first'],v['second'])==(a,b) and x['common_final']<=r['common']<=min(x['trees'],y['trees'])
              and x['trees']-r['common']==r['first_only'] and y['trees']-r['common']==r['second_only']
              and r['combined']==x['trees']+r['second_only']
              and (r['first_only']==0)==nested and r['second_only']>0,
              'wrong projected alternatives')
        result.append(v)
    return result


def summarize(out,root,verify=False):
    damaged = dict(nested='B33 patch: noncrossing choices',swap='B33 patch: repeated state or mismatched span',
                   repeat='B33 patch: repeated state or mismatched span',restricted='B29 patch: intersecting grafts')
    for test,error in damaged.items():
        check((out/(test+'.log')).read_text()==error+'\n','expected rejection '+test)
    results = dict(sankoff=controls(out,[]))
    results.update(radius_two(out))
    src = root/'larch3-A32-B32.KvjqtxmH/distance'
    steps = stages(out,src)
    results.update(growth(out,src,root,steps))
    results.update(overlap(out,src,steps,results['predicted'],results['projection']))
    results.update(proofs(out,root,steps))
    results['next']=future(out,results['crossing'],steps)
    results['next-order']=forecast(out,src.parent/'enrichment/full/restricted.tsv',results['next'])
    results['comparison']=comparison(out,results['projection'])
    product = one(out/'product-control.tsv')
    check(product['clean']==product['clean_pairs']==2 and product['changed']==product['common_pairs']==3
          and product['changed_pairs']==5 and product['shared_products']>0
          and product['trees']==product['self_pairs']==steps[9]['after'], 'ambiguity control')
    results['product-control']=[product]
    union,coverage = results['union'][0],results['coverage'][0]
    check(union['trees']+union['uncertified_at_three']==coverage['trees'], 'coverage gap')
    for name,rows in results.items():
        path = out/f'd10-distance-{name}.tsv'
        check(rows and all(v.keys()==rows[0].keys() for v in rows), 'empty or inconsistent '+name)
        if verify:
            expected = [{k:str(v) for k,v in row.items()} for row in rows]
            check(records(path)==expected and records(CURRENT/path.name)==expected, f'changed {name} summary')
        else:
            emit(path,rows)

    files = sorted([*out.rglob('*.tsv'),out/'full/adjacent.log',out/'full/envelope.log',out/'anchors.txt',
                    *(out/(name+'.log') for name in damaged)])
    expected = ['distance/'+str(f.relative_to(out)) for f in files]
    pins = out/'d10-distance-pins.sha256'
    if verify:
        paths = [line.split('  ',1)[1] for line in pins.read_text().splitlines()]
        check(paths==expected,'missing, extra or reordered receipts')
    else:
        with pins.open('w') as stream:
            for path,name in zip(files,expected,strict=True):
                print(digest(path),name,sep='  ',file=stream)


if __name__ == '__main__':
    check(argv[3:] in ([], ['--check']), 'expected DISTANCE_DIR RESULTS_ROOT [--check]')
    summarize(Path(argv[1]).resolve(), Path(argv[2]).resolve(), bool(argv[3:]))
