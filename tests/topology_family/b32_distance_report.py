"""Check raw two-move coverage and all fifteen conditional certificates."""
from collections import defaultdict
from pathlib import Path
from sys import argv

from b20_distance_report import check, emit, one, records
from b24_distance_report import digest
from b27_distance_report import controls, high_degree
from b28_distance_domains import domains, tiny_domains
from b28_distance_report import mixed, numbers
from b28_distance_witness import donors, observations
from b30_distance_report import direct
from b31_distance_report import active, dictionary, reuse
from b32_distance_growth import PHASES, growth, stages

PUB = Path(__file__).resolve().parents[2]/'publication'
PREV, CURRENT = PUB/'A31-B31', PUB/'A32-B32'


def radius_two(out):
    full = out/'full'
    expanded = one(full/'expanded.tsv')
    n = expanded['trees']
    direct, = [numbers(v, 'phase') for v in records(PREV/'b31-enrich-result.tsv')
               if v['phase'] == 'direct']
    check(n == direct['total'] == direct['common']+direct['new'] and not direct['lost']
          and direct['common'] == one(PREV/'d10-distance-coverage.tsv')['trees']
          and direct['score'] == expanded['score'] == 629
          and expanded['states'] >= expanded['compact_states'] == direct['states'] >= expanded['spans']
          and expanded['rules'] >= expanded['compact_rules'] == direct['products'], 'raw expansion')
    physical = one(full/'volume.tsv')
    compact, = records(out/'marked.tsv')
    check(compact['panel'] == 'B31' and numbers(compact, 'panel') == physical,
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
    src = root/'larch3-A31-B31.hrSfmI5A/distance'
    tips = observations(root/'larch3-A19-B19.eMcgLgLA/enrichment/obs.txt')
    costs = {v['state']:v for v in map(numbers,records(out/'U-costs.tsv'))}
    result = defaultdict(list)
    for j,r in enumerate(steps):
        directory = out/PHASES[j]
        i = r['state']
        a,b = [directory/f'{i}-{tag}.tsv' for tag in ('old','new')]
        path = (out/'probe' if j<2 else directory)/str(i)
        gate = one(path/'gate.tsv')
        result['gates'].append(dict(step=j,**gate))
        check(gate['state'] == i and gate['trees'] == r['active_new'] and gate['added'] == r['added']
              and 0 <= gate['miss'] <= gate['original_exposed'], 'incorrect original gate')
        if j<2:
            check(gate == one(src/f'next/{i}-gate.tsv') and gate['minimal_floor']<629 and not gate['eligible'],
                  'previous probe gate changed')
        if j<12:
            proof = direct(path)
            if proof['outside_products']:
                check(gate['original_exposed']==proof['outside0'] and gate['miss']==proof['miss0'],
                      'different original floor')
            result['literal'].append(dict(step=j,state=i,**proof))
            if j>=2:
                c = costs[i]
                check(0<=r['all_imports']-r['prior_imports']<=r['donor_rules']
                      and (j>2 or not r['prior_imports'])
                      and (j==2 or r['prior_imports']==steps[j-1]['all_imports'])
                      and (r['exterior']==c['first'] if j<11 else r['exterior']>c['first']),
                      'incorrect shared or conditional charge')
                result['imports'].append(dict(step=j,state=i,first=c['first'],exterior=r['exterior'],
                    donor=r['donor_rules'],cumulative=r['all_imports'],
                    shared=r['donor_rules']+r['prior_imports']-r['all_imports']))
        else:
            check(gate['eligible']==1 and gate['minimal_floor']==629 and not gate['miss']
                  and not gate['missing'], 'unlicensed anchor')
            layers,trials,proof = mixed(path,gate,[])
            old = src/'plan'/str((1484,6855,24492)[j-12])
            shared,cells = reuse(old,path,proof,trials)
            result['proof'].append(dict(step=j,state=i,**proof))
            for key,rows in (('frontier',layers),('mixed',trials),('retained',shared),('reuse',cells)):
                result[key].extend(dict(step=j,state=i,**v) for v in rows)
            check(layers[0]['rules']==r['exterior'], 'exterior charge changed')
        check(proof['tips']==r['tips'] and proof['before']==r['active_old'] and proof['after']==r['active_new'],
              'unpriced active slice')
        rows = donors(path,r['mask'],a,b,tips,proof)
        result['domains'].extend(domains(str(i),a,r['mask'],tips,rows))
        result['donors'].extend(dict(step=j,state=i,**{k:v for k,v in item.items() if not k.endswith('_tree')})
                                for item in rows)
        stage = {k:v for k,v in r.items() if k not in ('prior_imports','all_imports')}
        result['stages'].append(dict(step=j,**stage) | {'mask':f"{r['mask']:x}"})
    check(len(result['literal'])==12 and len(result['proof'])==3 and result['domains']
          and any(',' in r['domains'] for r in result['donors']), 'missing proof steps')
    result['domain-checks']=tiny_domains()
    return result


def overlap(out,steps,expected):
    history = records(out/'history.tsv')
    names = ['A','B','H','R','X','W','Z','P','N','M','K','D','E','U','batch','F',
             'both','legacy','fixed','reverse','priced','nine','full']
    check([r['panel'] for r in history]==names, 'missing comparison')
    n = {r['panel']:int(r['trees']) for r in history}
    for r in history:
        tag = r['panel']
        intersection = 0 if tag in ('A','B') else n['R'] if tag=='H' else min(n[tag],n['priced'])
        check(int(r['common_final'])==intersection and int(r['common_B31'])==n[tag]
              and 0<=int(r['common_B30'])<=n[tag] and 0<=int(r['common_F'])<=intersection,
              'wrong physical comparison')
        if tag in ('F','fixed'):
            check(int(r['common_B30'])==n['E'], 'wrong fixed comparison')
        if tag in ('priced','reverse','nine','full'):
            check(int(r['common_F'])==n['F'], 'missing refreshed family')
    saved = {r['panel']:int(r['trees']) for r in records(PREV/'d10-distance-history.tsv')}
    prev = one(PREV/'d10-distance-union.tsv')
    planned, = {int(r['self_pairs']) for r in records(PREV/'d10-distance-next.tsv')}
    base, = [int(v['after']) for v in records(PREV/'d10-distance-stages.tsv') if v['state']=='17253']
    check(all(n[k]==saved[k] for k in 'ABHRXWZPNM') and n['K']==base==steps[0]['before']
          and n['U']==n['both']==steps[1]['after'] and n['batch']==steps[11]['after']
          and n['D']==prev['final']==saved['reverse'] and n['reverse']==n['priced']==steps[-1]['after']
          and n['E']==n['legacy']==planned and n['F']==n['fixed']
          and prev['score']==629 and not prev['strict_at_radius_three']
          and prev['previous']-prev['old_replaced']==prev['trees']-n['D']>0, 'old accounting')
    for folder,label in (('current','both'),('legacy','legacy'),('fixed','F'),('reverse','fixed'),('plan','reverse')):
        check(int((out/folder/'reverse.count').read_text())==n[label], 'wrong reverse count')
    observed = list(map(numbers,records(out/'overlap.tsv')))
    parents = list(map(numbers,records(out/'parents.tsv')))
    seen = known = n['K']
    for j,(s,v,p,predicted) in enumerate(zip(steps,observed,parents,expected,strict=True)):
        check(all(s[k]==v[k] for k in ('before','after','active_old','active_new','added'))
              and v['common_B30']-seen==v['added_B30']==v['added']-v['added_since_B30']
              and v['common_D']-known==v['added_D']==v['added']-v['added_union']
              and all(v[k]==value for k,value in predicted.items())
              and 0<=v['added_D']<=v['added_B30']<=v['added'], 'incorrect prior intersection')
        check(j==v['step']==p['step'] and s['tips']==p['tips']
              and p['exteriors']*p['inside']==s['active_old'] and p['exteriors']*p['full']==s['active_new']
              and p['matched_products']>=max(p['old_products'],p['new_products'])
              and p['old_products']>=p['parent_states']>=p['parent_spans']>0, 'incorrect parent partition')
        seen,known = v['common_B30'],v['common_D']
    new = n['priced']-n['D']
    total = prev['trees']+new
    fresh = n['priced']-seen
    direct, = [r for r in records(PREV/'b31-enrich-result.tsv') if r['phase']=='direct']
    check(known==n['D'] and sum(v['added_union'] for v in observed)==new and 0<fresh<=new
          and total-fresh<=int(direct['common']) and fresh<=int(direct['new'])
          and total<int(direct['total']), 'bad disjoint increment')
    union = dict(trees=total,previous=prev['trees'],additional=new,old_replaced=n['D'],final=n['priced'],
                 common_B30=total-fresh,new_since_B30=fresh,uncertified_at_three=int(direct['total'])-total,
                 score=629,strict_at_radius_three=0)
    parts = [('already_priced',n['D']),('first',n['E']-n['D']),('refreshed',n['F']-n['E']),
             ('batch_old',seen-n['E']),('batch_fresh',n['priced']-seen-n['F']+n['E'])]
    check(min(v for k,v in parts)>0 and sum(v for k,v in parts[1:])==new and parts[2][1]+parts[4][1]==fresh,
          'incorrect donor partition')
    partition = [dict(part=k,trees=v,additional=v if j else 0) for j,(k,v) in enumerate(parts)]
    predictions = [dict(step=j,state=steps[j]['state'],**v) for j,v in enumerate(expected)]
    return dict(history=history,parents=parents,overlap=observed,predicted=predictions,partition=partition,union=[union])


def isolated(out,src,steps):
    # Keep every donor fixed at B30, add just 18939 and update the
    # exterior of the old 20-tip anchor. Compare the entire dictionary.
    directory = out/'isolated'
    prior = src/'plan/1484'
    first,anchor = active(directory)
    closed = direct(out/'probe/18939')
    other = direct(out/'probe/25818')
    check(first==steps[0] and not closed['closed0']
          and closed['new_profiles']==closed['literal']==closed['prior_profiles']
          and other['closed0'] and other['literal']<other['new_profiles'],
          'different unedited closures')
    for tag in ('old','new','all'):
        check(digest(directory/f'18939-{tag}.tsv')==digest(out/f'first/18939-{tag}.tsv'),
              'wrong isolated case')
    gate = one(directory/'gate.tsv')
    layers,trials,proof = mixed(directory,gate,[])
    before = one(prior/'optional.tsv')
    previous = list(map(numbers,records(prior/'mixed.tsv')))
    old,now = dictionary(prior),dictionary(directory)
    check(anchor['state']==gate['state']==1530 and anchor['mask']==steps[12]['mask']
          and anchor['before']==first['after'] and anchor['active_old']==proof['before']
          and anchor['active_new']==proof['after'] and anchor['added']==anchor['after']-anchor['before']
          and anchor['active_new']*before['before']==anchor['active_old']*before['after'],
          'changed comparison anchor')
    details = list(map(numbers,records(directory/'delta.tsv')))
    work = ('background','below','propagated')
    updates = 0
    for d,(row,p,t,a,b) in enumerate(zip(details,previous,trials,old,now,strict=True)):
        check(row['budget']==d and row['tips']==20 and row['marked']>0 and row['direct']==1 and row['best']==629
              and row['old_failed']==p['strong'] and row['failed']==t['strong']
              and row['previous']==len(a)==p['frontier'] and row['frontier']==len(b)==t['frontier']
              and all(b[k]<=v for k,v in a.items()) and row['cheaper']==sum(b[k]<v for k,v in a.items())
              and row['touched']>=len(b)-len(a)+row['cheaper']
              and 0<=row['changed_failed']<=row['failed']<=row['old_failed']+row['changed_failed']
              and all(row[k]==details[0][k] for k in work+('trials','survived','prices','inside_work')),
              'wrong incremental result or missing direct test')
        updates += row['changed_failed']*sum(v['interior_open'] for v in trials[:3-d])
    v = details[0]
    check(v['trials']==updates<=proof['open_trials'] and v['survived']<=proof['remaining']
          and v['prices']<=proof['resolved'] and min(v[k] for k in work)>0, 'incorrect incremental pairing')
    summary = dict(changed=18939,anchor=1530,old_state=1484,direct=layers[0]['work'],
                   incremental=sum(v[k] for k in work),direct_pairs=proof['open_trials'],
                   incremental_pairs=updates,best=proof['best'])
    return dict(delta=details,isolated=[summary])


def summarize(out,root,verify=False):
    damaged = dict(nested='B32 patch: noncrossing batch',swap='B32 patch: repeated state or mismatched span',
                   repeat='B32 patch: repeated state or mismatched span',restricted='B29 patch: intersecting grafts')
    for test,error in damaged.items():
        check((out/(test+'.log')).read_text()==error+'\n','expected rejection '+test)
    results = dict(sankoff=controls(out,[]))
    results.update(radius_two(out))
    src = root/'larch3-A31-B31.hrSfmI5A/distance'
    steps = stages(out,src)
    choices,expected = growth(out,src,steps)
    results.update(choices)
    results.update(overlap(out,steps,expected))
    results.update(proofs(out,root,steps))
    results.update(isolated(out,src,steps))
    product = one(out/'product-control.tsv')
    check(product['clean']==product['clean_pairs']==2 and product['changed']==product['common_pairs']==3
          and product['changed_pairs']==5 and product['shared_products']>0
          and product['trees']==product['self_pairs']==steps[1]['after'], 'ambiguity control')
    results['product-control']=[product]
    union,coverage = results['union'][0],results['coverage'][0]
    check(union['trees']+union['uncertified_at_three']==coverage['trees'], 'coverage gap')
    for name,rows in results.items():
        path = out/f'd10-distance-{name}.tsv'
        check(rows and all(v.keys() == rows[0].keys() for v in rows), 'empty or inconsistent '+name)
        if verify:
            expected = [{k:str(v) for k,v in row.items()} for row in rows]
            check(records(path) == expected and records(CURRENT/path.name) == expected,
                  f'changed {name} summary')
        else:
            emit(path,rows)

    files = sorted([*out.rglob('*.tsv'), out/'full/adjacent.log', out/'full/envelope.log', out/'order.txt',
                    *out.glob('*/reverse.count'), *(out/(name+'.log') for name in damaged)])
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
