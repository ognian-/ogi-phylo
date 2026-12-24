"""Check raw two-move coverage and all eleven conditional certificates."""
from collections import defaultdict
from pathlib import Path
from sys import argv

from b20_distance_report import check, emit, one, records
from b24_distance_report import digest
from b27_distance_report import controls, high_degree
from b28_distance_domains import domains, tiny_domains
from b28_distance_report import mixed, numbers
from b28_distance_witness import donors, observations
from b29_distance_order import plan
from b29_distance_report import table
from b30_distance_report import direct
from b31_distance_growth import CHOSEN, marked, next_round, prefixes, scan
from b31_distance_order import predict

PUB = Path(__file__).resolve().parents[2]/'publication'
PREV, CURRENT = PUB/'A30-B30', PUB/'A31-B31'


def radius_two(out):
    full = out/'full'
    expanded = one(full/'expanded.tsv')
    n = expanded['trees']
    direct, = [numbers(v, 'phase') for v in records(PREV/'b30-enrich-result.tsv')
               if v['phase'] == 'direct']
    check(n == direct['total'] == direct['common']+direct['new'] and not direct['lost']
          and direct['common'] == one(PREV/'d10-distance-coverage.tsv')['trees']
          and direct['score'] == expanded['score'] == 629
          and expanded['states'] >= expanded['compact_states'] == direct['states'] >= expanded['spans']
          and expanded['rules'] >= expanded['compact_rules'] == direct['products'], 'raw expansion')
    physical = one(full/'volume.tsv')
    compact, = records(out/'marked.tsv')
    check(compact['panel'] == 'B30' and numbers(compact, 'panel') == physical,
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


SOURCES = ['residual']*2 + ['fresh']*2 + ['plan']*7


def active(directory):
    return [numbers(r,'mask') | {'mask': int(r['mask'],16)} for r in records(directory/'active.tsv')]


def stages(out):
    steps = []
    previous = None
    for phase,filename in (('residual','T-legacy'),('fresh','U-candidates'),('plan','J-candidates')):
        menu = table(out/(filename+'.tsv'))
        for r in active(out/phase):
            cut = menu[r['state']]
            check(phase == SOURCES[len(steps)] and all(r[k] == cut[k] for k in ('state','image','tips','mask'))
                  and (previous is None or r['before'] == previous)
                  and r['active_new']*cut['inside'] == r['active_old']*cut['full']
                  and r['active_new']-r['active_old'] == r['added'] == r['after']-r['before'] > 0
                  and min(r['exterior'],r['donor_rules']) > 0, 'incorrect substitution mass or identity')
            previous = r['after']
            steps.append(r)
    check([s['state'] for s in steps] == [10984,10985,22162,22163] + CHOSEN['J']
          and [s['image'] for s in steps] == [58991,58992,99728,99729,58995,58997,71701,71701,4301,32389,325916],
          'wrong targets')
    a,b,c,d = [steps[i]['mask'] for i in (0,2,4,6)]
    check(a != c and b != d and a & c == a and b & d == d and not c & b,
          'missing containment in either direction')
    result = out/'plan/24492-all.tsv'
    check(digest(out/'plan/reverse.tsv') == digest(result)
          and int((out/'plan/reverse.count').read_text()) == previous, 'order changed the grammar')
    return steps


def growth(out, root, steps):
    d29 = root/'larch3-A29-B29.mhdFDpuN/distance'
    d30 = root/'larch3-A30-B30.H0IyfLus/distance'
    panels = {r['panel']:int(r['trees']) for r in records(out/'panels.tsv')}
    paths = dict(V=d29/'second/13233-all.tsv',U=out/'residual/10985-all.tsv',J=out/'fresh/22163-all.tsv')
    targets = dict(V=(int(records(out/'V-costs.tsv')[0]['anchor_total']),panels['fixed_single'],panels['fixed']),
                   U=(panels['restored'],panels['old_single'],panels['old_nested']),
                   J=(panels['reanchored'],panels['nested_single'],steps[-1]['after']))
    check(panels['restored'] < panels['old_nested'] < panels['fixed'] == panels['reanchored']
          and panels['same_prefix'] == steps[3]['after'], 'unexpected panel relation')
    order, alternatives = plan(out/'edges.tsv')
    edge = {(int(v['set']),int(v['index'])):numbers(v) for v in records(out/'edges.tsv')}
    check((out/'order.txt').read_text() == ''.join(f"{r['state']} {r['image']}\n" for r in order),
          'changed planner order')
    result = defaultdict(list, order=alternatives)
    for label,path in paths.items():
        menu = table(out/(label+('-legacy.tsv' if label == 'U' else '-candidates.tsv')))
        goal = targets[label]
        cuts,costs,results = scan(out,label,path,menu,goal)
        for key,rows in results.items():
            result[key].extend(rows)
        common,hist,distribution,parts = marked(label,path,cuts,costs,goal,steps[4:])
        result['visits'].extend(distribution)
        result['increments'].extend(parts)
        for i,model in enumerate(('single_state','all_states')):
            cases = [v for v in results['joint'] if v['model'] == model]
            check(goal[0] < goal[1] < goal[2] and cases, 'missing intervention results')
            result['ceiling'].append(dict(panel=label,model=model,trees=goal[i+1],anchor_total=goal[0],
                                     additional=goal[i+1]-goal[0],disjoint_sets=sum(v['sets'] for v in cases),
                                     best_rival_bound=max(v['upper_rival'] for v in cases)))
        if label == 'V':
            expected = prefixes(table(d30/'V-candidates.tsv'),cuts,common,steps[:4],panels)
        elif label == 'J':
            prior = 0
            for r,s in zip(order,steps[4:],strict=True):
                i = r['index']
                check(all(s[k] == r[k] for k in ('state','image','tips','donor_rules'))
                      and cuts[i]['state'] == r['state'] and s['exterior'] == edge[prior,i]['exterior'],
                      'different active sequence or cost')
                if i < 4:
                    price = costs[r['state']]
                    check(price['first'] == edge[0,i]['exterior'] and price['last'] == edge[112,i]['exterior'],
                          'wrong anchored cost')
                prior |= 1 << i
            pairs,models = predict(path,d30.parent/'enrichment/full/restricted.tsv',cuts,hist,edge)
            check(models[-1]['actual'] == alternatives[0]['total'] and not models[-1]['wrong_totals']
                  and models[-2]['wrong_totals'] > 0, 'unverified joint retirement')
            result.update(cooccurrence=pairs,predictors=models)
    check(result['recounts'], 'missing exact competitor')
    return result,expected,panels


def dictionary(path):
    # Compare complete responses across runs. Local numbering can change
    # even when the exposed forest and its price are both unchanged.
    names = {r['id']:tuple(int(w,16) for w in r['words'].split(',')) for r in records(path/'profiles.tsv')}
    prices = [{} for _ in range(3)]
    for row in records(path/'exterior.tsv'):
        layer = prices[int(row['budget'])]
        key = tuple(sorted(names[i] for i in row['ports'].split(',')))
        check(key not in layer, 'duplicate exposed response')
        layer[key] = int(row['charge'])
    return prices


def reuse(old, fresh, proof, trials):
    before = one(old/'optional.tsv')
    prior = list(map(numbers,records(old/'mixed.tsv')))
    past,now = dictionary(old),dictionary(fresh)
    shared = []
    for d,(a,b) in enumerate(zip(past,now)):
        common = a.keys() & b.keys()
        same = sum(a[k] == b[k] for k in common)
        cheaper = sum(b[k] < a[k] for k in common)
        dearer = sum(b[k] > a[k] for k in common)
        check(same+cheaper+dearer == len(common) and len(a) == prior[d]['frontier']
              and len(b) == trials[d]['frontier'], 'changed frontier')
        shared.append(dict(budget=d,previous=len(a),current=len(b),same=same,cheaper=cheaper,
                           dearer=dearer,new=len(b)-len(common),missing=len(a)-len(common)))
    cells = list(map(numbers,records(fresh/'reuse.tsv')))
    pairs = [(d,h) for d in range(3) for h in range(3-d)]
    for v,(d,h) in zip(cells,pairs,strict=True):
        check((v['outer_budget'],v['inner_budget']) == (d,h)
              and v['prior_frontier'] == prior[d]['frontier'] and v['frontier'] == trials[d]['frontier']
              and v['old_exterior'] == prior[d]['strong'] and v['new_exterior'] == trials[d]['strong']
              and v['old_interior'] == prior[h]['interior_open'] and v['new_interior'] == trials[h]['interior_open']
              and 0 <= v['transferred_interior'] <= min(v['old_interior'],v['new_interior'])
              and 0 <= v['transferred_exterior'] <= min(v['old_exterior'],v['new_exterior'],
                  shared[d]['same']+shared[d]['dearer'])
              and v['prior_work'] == before['inside_products'] and v['work'] == proof['inside_products'],
              'unmatched pair coordinates')
        check(v['pairs'] == v['new_exterior']*v['new_interior'] == v['transferred']+v['tested']
              and v['old_pairs'] == v['old_exterior']*v['old_interior']
              and v['transferred'] == v['transferred_interior']*v['transferred_exterior']
              and v['tested'] >= v['survived'] >= 0 and v['prices'] >= v['survived']
              and before['best'] == proof['best'] == v['best'] == 629, 'bad price transfer')
    check(sum(v['old_pairs'] for v in cells) == before['open_trials']
          and sum(v['pairs'] for v in cells) == proof['open_trials']
          and sum(v['survived'] for v in cells) <= proof['remaining']
          and sum(v['prices'] for v in cells) <= proof['resolved'], 'missing pair cells')
    return shared,cells


def probe(out, d30, tips, step, r, proof):
    i = r['state']
    if step < 2:
        original = (10241,10242)[step]
        gate = one(d30/f'residual/{original}-gate.tsv')
        local = d30/f'residual/{original}-local.tsv'
    else:
        original = i
        phase = 'probe' if step in (4,6) else 'probe-extra'
        directory = out/phase
        cut, = [v for v in active(directory) if v['state'] == i]
        gate = one(directory/str(i)/'gate.tsv')
        check(all(r[k] == cut[k] for k in ('tips','image','mask'))
              and gate['trees'] == cut['active_new'] and gate['added'] == cut['added'],
              'changed probe')
        a,b = [directory/f'{i}-{tag}.tsv' for tag in ('old','new')]
        rows = donors(directory/str(i),r['mask'],a,b,tips,proof)
        check(not domains(str(i),a,r['mask'],tips,rows), 'extra disputed projection')
        local = directory/str(i)/'local.tsv'
    layers = list(map(numbers,records(local)))
    check(gate['state'] == original and gate['original_exposed'] >= gate['miss'] > 0
          and gate['minimal_floor'] < 629 and not gate['eligible']
          and layers[0]['old_closed'] == proof['prior_profiles']
          and layers[0]['new_closed'] == proof['new_profiles'], 'incorrect probe identity')
    result = []
    for d,v in zip(range(3),layers,strict=True):
        check(v['budget'] == d and v['work'] == proof['inside_products']
              and 0 <= v['missing_open'] == proof[f'open{d}'] <= v['new_open']
              and 0 <= v['missing_closed'] == proof[f'closed{d}'] <= v['new_closed'],
              'probe and completed interior disagree')
        result.append(dict(step=step,state=i,source_state=original,original_exposed=gate['original_exposed'],
                           original_floor=gate['minimal_floor'],**v))
    return result


def proofs(out, root, steps):
    d30 = root/'larch3-A30-B30.H0IyfLus/distance'
    tips = observations(root/'larch3-A19-B19.eMcgLgLA/enrichment/obs.txt')
    result = defaultdict(list)
    for j,r in enumerate(steps):
        directory = out/SOURCES[j]
        i = r['state']
        a,b = [directory/f'{i}-{tag}.tsv' for tag in ('old','new')]
        path = directory/str(i)
        gate = one(path/'gate.tsv')
        result['gates'].append(dict(step=j,**gate))
        check(gate['state'] == i and gate['trees'] == r['active_new'] and gate['added'] == r['added']
              and 0 <= gate['miss'] <= gate['original_exposed'], 'incorrect original gate')
        if j < 8:
            proof = direct(path)
            check(gate['minimal_floor'] < 629 and gate['eligible'] == 0 and gate['miss'] > 0,
                  'wrong rejected exterior')
            if proof['outside_products']:
                check(gate['original_exposed'] == proof['outside0'] and gate['miss'] == proof['miss0'],
                      'different original floor')
            if j not in (2,3):
                result['transferred'].extend(probe(out,d30,tips,j,r,proof))
            result['literal'].append(dict(step=j, state=i, **proof))
        else:
            check(gate['eligible'] == 1 and gate['minimal_floor'] == 629 and not gate['miss']
                  and not gate['missing'], 'unlicensed graft')
            layers, trials, proof = mixed(path,gate,[])
            old = d30/'plan'/str((1437,5737,18444)[j-8])
            shared, cells = reuse(old,path,proof,trials)
            if i == 6855:
                # The equal-sized one-edit interiors are a negative
                # control for transferring prices by cardinality.
                diff = records(path/'differences.tsv')
                old_count = sum(v['side'] == 'old' for v in diff)
                fresh_count = sum(v['side'] == 'fresh' for v in diff)
                cell, = [v for v in cells if v['inner_budget'] == v['outer_budget'] == 1]
                check(old_count == fresh_count == cell['new_interior']-cell['transferred_interior'] == 6
                      and cell['old_interior'] == cell['new_interior']
                      and len({v['profiles'] for v in diff}) == len(diff) == old_count+fresh_count,
                      'unexpected interior signature count')
                for v in diff:
                    profiles = v['profiles'].split(',')
                    check(v['budget'] == '1' and v['price'] == '61' and v['other_price'] == '-'
                          and 2 <= len(profiles) <= 3 and profiles == sorted(profiles)
                          and all(len(k) == 320 and int(k,16) for k in profiles),
                          'invalid signature replacement')
                check([v['profiles'].count(',')+1 for v in diff if v['side']=='old'] == [2]*6
                      and sorted(v['profiles'].count(',')+1 for v in diff if v['side']=='fresh') == [2]+[3]*5,
                      'incorrect port arity changes')
                result['changes'] = diff
            result['proof'].append(dict(step=j,state=i,**proof))
            for key,rows in (('frontier',layers),('mixed',trials),('retained',shared),('reuse',cells)):
                result[key].extend(dict(step=j,state=i,**v) for v in rows)
            check(layers[0]['rules'] == r['exterior'], 'exterior cost changed')
        check(proof['tips'] == r['tips'] and proof['before'] == r['active_old']
              and proof['after'] == r['active_new'], 'unpriced active slice')
        rows = donors(path,r['mask'],a,b,tips,proof)
        result['domains'].extend(domains(str(i),a,r['mask'],tips,rows))
        result['donors'].extend(dict(step=j,state=i,**{k:v for k,v in item.items() if not k.endswith('_tree')})
                                for item in rows)
        result['stages'].append(dict(step=j,**r) | {'mask':f"{r['mask']:x}"})
    check(len(result['literal']) == 8 and len(result['proof']) == 3 and result['domains']
          and any(',' in r['domains'] for r in result['donors']), 'missing proof steps')
    result['domain-checks'] = tiny_domains()
    return result


def isolated(out, root, steps, expected):
    directory = out/'isolated'
    old = root/'larch3-A30-B30.H0IyfLus/distance/plan'
    check(digest(directory/'24492-all.tsv') == digest(out/'panels/restored.tsv'),
          'wrong old ceiling')
    for j in (0,1):
        p = direct(out/'residual'/str(steps[j]['state']))
        check(not p['closed0'] and p['literal'] == p['new_profiles'] == p['prior_profiles'],
              'unchanged zero-budget responses required')
    details, summary = [], []
    for j,(step,idx) in enumerate(zip(active(directory),(1437,5737,18444),strict=True)):
        i = step['state']
        source = old/str(idx)
        prior = one(source/'optional.tsv')
        old_layers = list(map(numbers,records(source/'frontier.tsv')))
        old_pairs = list(map(numbers,records(source/'mixed.tsv')))
        check(i == steps[j+8]['state'] and step['mask'] == steps[j+8]['mask']
              and step['before'] == expected[j+7]['common_C'] and step['after'] == expected[j+8]['common_C']
              and step['active_new']-step['active_old'] == step['added'] == step['after']-step['before']
              and step['active_new']*prior['before'] == step['active_old']*prior['after'],
              'unmatched old donor')
        rows = list(map(numbers,records(directory/f'{i}.tsv')))
        work_keys = ('background','below','propagated')
        updates = 0
        for d,(r,b,m) in enumerate(zip(rows,old_layers,old_pairs,strict=True)):
            check(r['budget'] == d and r['tips'] == step['tips'] and r['marked'] > 0
                  and r['direct'] == int(j == 0) and r['best'] == 629
                  and r['old_failed'] == m['strong'] and r['previous'] == m['frontier'] == b['frontier']
                  and r['frontier'] >= r['previous'] and r['frontier']-r['previous']+r['cheaper'] <= r['touched']
                  and 0 <= r['changed_failed'] <= r['failed'] <= r['old_failed']+r['changed_failed']
                  and r['trials'] >= r['survived'] >= 0 and r['prices'] >= r['survived']
                  and all(r[k] == rows[0][k] for k in work_keys+('trials','survived','prices','inside_work')),
                  'inconsistent incremental work')
            updates += r['changed_failed']*sum(e['interior_open'] for e in old_pairs[:3-d])
            details.append(dict(state=i,**r))
        check(r['trials'] == updates and min(r[k] for k in work_keys) > 0,
              'wrong incremental pair count')
        summary.append(dict(state=i,prior_state=idx,tips=step['tips'],previous=step['before'],
                            trees=step['after'],prior_work=old_layers[0]['work'],work=sum(r[k] for k in work_keys),
                            prior_trials=prior['open_trials'],trials=updates,prices=r['prices']))
    control = directory/'direct'
    v,w = one(control/'optional.tsv'),one(old/'1437/optional.tsv')
    old_mixed = records(old/'1437/mixed.tsv')
    check(dictionary(control) == dictionary(old/'1437') and records(control/'mixed.tsv') == old_mixed
          and all(v[k] == w[k] for k in v if k not in ('before','after'))
          and v['before'] == active(directory)[0]['active_old'] and v['after'] == active(directory)[0]['active_new'],
          '20-tip direct comparison')
    return dict(delta=details, isolated=summary,
                **{'delta-control':records(control/'frontier.tsv')})


def overlap(out, steps, expected, panels):
    history = records(out/'history.tsv')
    names = ['A','B','H','R','X','W','Z','P','N','M','C','V','T','U','J','reverse',*panels]
    check([r['panel'] for r in history] == names and len(names) == 24, 'missing comparison')
    n = {r['panel']:int(r['trees']) for r in history}
    for r in history:
        tag = r['panel']
        intersection = 0 if tag in ('A','B') else n['R'] if tag == 'H' else n[tag]
        check(int(r['common_final']) == intersection and int(r['common_B30']) == n[tag]
              and 0 <= int(r['common_B29']) <= n[tag] and 0 <= int(r['common_fixed']) <= intersection,
              'wrong physical comparison')
        if tag in ('old_nested','restored','old_single'):
            check(int(r['common_fixed']) == n['C'] and int(r['common_B29']) == n[tag],
                  'old alternative coverage')
        if tag in ('reverse','reanchored','nested_single'):
            check(int(r['common_fixed']) == n['fixed'], 'missing fixed family')
    baseline = {'V':'V','T':'T','U':'U','J':'U','same_prefix':'U','fixed':'C','reanchored':'C',
                'nested_single':'old_single','reverse':'old_nested'}
    check(all(int(v['common_B29']) == n[baseline[v['panel']]] for v in history if v['panel'] in baseline),
          'unmatched prior population')
    saved = {r['panel']:int(r['trees']) for r in records(PREV/'d10-distance-history.tsv')}
    prev = one(PREV/'d10-distance-union.tsv')
    ceiling, = [int(r['trees']) for r in records(PREV/'d10-distance-ceiling.tsv') if r['model'] == 'all_states']
    base, = [int(v['after']) for v in records(PREV/'d10-distance-stages.tsv') if v['state'] == '16115']
    check(all(n[k] == saved[k] for k in 'ABHRXWZPNV') and all(n[k] == v for k,v in panels.items())
          and n['T'] == base == steps[0]['before'] and n['U'] == steps[1]['after']
          and n['J'] == n['same_prefix'] == steps[3]['after'] and n['fixed'] == n['reanchored']
          and n['M'] == prev['final'] == saved['reverse'] and n['reverse'] == steps[-1]['after']
          and n['C'] == n['restored'] == ceiling and prev['score'] == 629 and prev['strict_at_radius_three'] == 0
          and prev['previous']-prev['old_replaced'] == prev['trees']-n['M'] > 0, 'old accounting')
    observed = list(map(numbers,records(out/'overlap.tsv')))
    parents = list(map(numbers,records(out/'parents.tsv')))
    seen = known = n['T']
    for j,(s,v,p,predicted) in enumerate(zip(steps,observed,parents,expected,strict=True)):
        check(all(s[k] == v[k] for k in ('before','after','active_old','active_new','added'))
              and v['common_B29']-seen == v['added_B29'] == v['added']-v['added_since_B29']
              and v['common_M']-known == v['added_M'] == v['added']-v['added_union']
              and all(v[k] == value for k,value in predicted.items())
              and 0 <= v['added_M'] <= v['added_B29'] <= v['added'], 'incorrect prior intersection')
        check(j == v['step'] == p['step'] and s['tips'] == p['tips']
              and p['exteriors']*p['inside'] == s['active_old'] and p['exteriors']*p['full'] == s['active_new']
              and p['matched_products'] >= max(p['old_products'],p['new_products'])
              and p['old_products'] >= p['parent_states'] >= p['parent_spans'] > 0,
              'incorrect incoming parent partition')
        seen,known = v['common_B29'],v['common_M']
    aliases = list(map(numbers,records(out/'aliases.tsv')))
    for j,r in zip(range(0,8,2),aliases,strict=True):
        check((r['first'],r['second']) == (j,j+1) and not r['common']
              and r['left'] == steps[j]['active_new'] and r['right'] == steps[j+1]['active_new']
              and steps[j]['mask'] == steps[j+1]['mask'], 'overlapping alternative contexts')
        r['same_image'] = int(steps[j]['image'] == steps[j+1]['image'])
    check(aliases[-1]['same_image'] == sum(r['same_image'] for r in aliases) == 1, 'missing shared image')
    new = n['reverse']-n['M']
    total = prev['trees']+new
    fresh = n['reverse']-seen
    direct, = [r for r in records(PREV/'b30-enrich-result.tsv') if r['phase'] == 'direct']
    check(seen == n['old_nested'] and known == n['M'] and sum(v['added_union'] for v in observed) == new and 0 < fresh <= new
          and total-fresh <= int(direct['common']) and fresh <= int(direct['new'])
          and total < int(direct['total']), 'bad disjoint increment')
    union = dict(trees=total, previous=prev['trees'], additional=new, old_replaced=n['M'], final=n['reverse'],
                 common_B29=total-fresh, new_since_B29=fresh, uncertified_at_three=int(direct['total'])-total,
                 score=629,strict_at_radius_three=0)
    # The fresh and old nested families meet the fresh fixed menu in F
    # and C respectively. Separate the extra starts needing both changes.
    parts = [('already_priced',n['M']),('residual',n['C']-n['M']),
             ('old_nested',n['old_nested']-n['C']),('updated_fixed',n['fixed']-n['C']),
             ('both',n['reverse']-n['old_nested']-n['fixed']+n['C'])]
    check(min(v for k,v in parts)>0 and sum(v for k,v in parts[1:]) == new
          and parts[3][1]+parts[4][1] == fresh, 'incorrect nested partition')
    partition = [dict(part=k,trees=v,additional=v if j else 0) for j,(k,v) in enumerate(parts)]
    return dict(history=history, parents=parents, aliases=aliases, overlap=observed,
                partition=partition, union=[union])


def summarize(out, root, verify=False):
    damaged = dict(alias='B29 patch: unlicensed cut or target', repeated='B31 patch: repeated old state',
                   swapped='B31 patch: partial donor', nested='B31 patch: intersecting grafts')
    for test,error in damaged.items():
        check((out/(test+'.log')).read_text() == error+'\n', 'expected rejection '+test)
    results = dict(sankoff=controls(out,[]))
    results.update(radius_two(out))
    steps = stages(out)
    choices,expected,panels = growth(out,root,steps)
    results.update(choices)
    results.update(next_round(out,steps))
    results.update(overlap(out,steps,expected,panels))
    results.update(isolated(out,root,steps,expected))
    results.update(proofs(out,root,steps))
    product = one(out/'product-control.tsv')
    check(product['clean'] == product['clean_pairs'] == 2
          and product['changed'] == product['common_pairs'] == 3 and product['changed_pairs'] == 5
          and product['shared_products'] > 0
          and product['trees'] == product['self_pairs'] == steps[3]['after'],
          'local sharing or global ambiguity control')
    results['product-control'] = [product]
    union,coverage = results['union'][0],results['coverage'][0]
    check(union['trees']+union['uncertified_at_three'] == coverage['trees'], 'coverage gap')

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
                    out/'plan/reverse.count', *(out/(name+'.log') for name in damaged)])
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
