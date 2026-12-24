"""Audit the menus, committed orders, and projected volumes on named states."""
from collections import defaultdict
from fractions import Fraction
from itertools import combinations
from math import prod
from pathlib import Path
from sys import argv

from b20_distance_report import check, emit, one, records
from b24_distance_report import digest
from b28_distance_report import numbers
from b29_distance_order import plan
from b29_distance_report import table, multiplicity
from b30_distance_joint import bound
from b30_distance_volume import contexts, split
from b31_distance_report import active
from b32_distance_cross import ANCHORS, NINE, RIGHT, crosses, data, prepare

FIRST = (18939,25818)
LAST = (1669,8797,31926)
BATCH = NINE+(28502,)
OLD = (1530,7458,26220)
PHASES = ['first']*2+['batch']*10+['plan']*3
OTHER = (14469,31397,31503,31518,31522)
ALIASES = (21930,21931,21932,21933)
MORE = OTHER+(31491,)+ALIASES


def stages(out,src):
    steps = []
    previous = None
    for phase,path,indices in (('first',src/'K-candidates.tsv',FIRST),
                               ('batch',out/'U-candidates.tsv',BATCH),
                               ('plan',out/'H-candidates.tsv',LAST)):
        menu = table(path)
        for i,r in zip(indices,active(out/phase),strict=True):
            c = menu[i]
            check(all(r[k] == c[k] for k in ('state','image','tips','mask'))
                  and (previous is None or r['before'] == previous)
                  and r['active_new']*c['inside'] == r['active_old']*c['full']
                  and r['active_new']-r['active_old'] == r['added'] == r['after']-r['before'] > 0
                  and min(r['exterior'],r['donor_rules']) > 0, 'incorrect substitution mass or identity')
            if phase == 'first':
                for part in ('old','new'):
                    check(digest(src/f'next/{i}-{part}.tsv') == digest(out/f'first/{i}-{part}.tsv'),
                          'joint and separate probes differ')
            previous = r['after']
            steps.append(r)
    check(digest(out/'current/reverse.tsv') == digest(out/'first/25818-all.tsv')
          and digest(out/'plan/reverse.tsv') == digest(out/'plan/31926-all.tsv'),
          'reversed prefix or final result')
    return steps


def menus(out,src):
    source = {'K':(src/'plan/17253-all.tsv',OLD),'U':(out/'first/25818-all.tsv',ANCHORS),
              'U-legacy':(out/'first/25818-all.tsv',ANCHORS),'H':(out/'batch/28502-all.tsv',LAST)}
    result = defaultdict(list)
    for label,(path,names) in source.items():
        menu = table(out/(label+('.tsv' if label=='U-legacy' else '-candidates.tsv')))
        anchors = [menu[i] for i in names]
        check(all(not a['mask']&b['mask'] for a,b in combinations(anchors,2)), 'overlapping anchors')
        occupied = sum(v['mask'] for v in anchors)
        counts = multiplicity(path)
        rows = list(map(numbers,records(out/f'{label}-costs.tsv')))
        costs = {c['state']:c for c in rows}
        candidates = {i for i,v in menu.items() if not v['mask']&occupied}
        check(candidates == costs.keys() and len(costs)==len(rows)
              and len({c['anchor_total'] for c in rows})==1,'incomplete candidate screen')
        for i,c in costs.items():
            r = menu[i]
            check(c['image']==r['image'] and c['tips']==r['tips'] and c['multiplicity']==counts[r['mask']]
                  and 0<c['first']<=c['last'] and c['after']>=c['before']==r['exterior']
                  and c['added_first']==r['gain'] and c['added_last']==(r['full']-r['inside'])*c['after'],
                  'incorrect exterior or gain')
        ranked = sorted(costs,key=lambda i:(-Fraction(costs[i]['added_last'],costs[i]['first']),i))
        by_gain = sorted(costs,key=lambda i:(-costs[i]['added_last'],i))
        result['screen'].append(dict(panel=label,positive=len(menu),disjoint=len(rows),
             spans=len({menu[i]['mask'] for i in costs}),images=len({r['image'] for r in rows}),
             anchor_total=rows[0]['anchor_total']))
        selected = FIRST if label=='K' else () if label=='H' else BATCH
        for j,i in enumerate(ranked):
            if j<12 or i in selected:
                result['costs'].append(dict(panel=label,rank=j+1,gain_rank=by_gain.index(i)+1,
                                             selected=int(i in selected),**costs[i]))
    return result


def compare(out):
    # Disjoint sets can have three spans on this menu. Use the all-set
    # recurrence to exclude singletons and triples. For pairs whose
    # bound survives, compare the actual joint derivative, including ties.
    q = []
    for label in ('K','U'):
        if label == 'U':
            menu,prices,masks,left,right,h,_ = data(out)
            chosen = (NINE[0],28502)
        else:
            menu = table(out/'K-candidates.tsv')
            prices = {r['state']:r for r in map(numbers,records(out/'K-costs.tsv'))}
            chosen = FIRST
        goal = sum(prices[i]['added_last'] for i in chosen)+(h[chosen] if label=='U' else 0)
        for grouped in (False,True):
            rows = bound(menu,prices,set(chosen),goal,grouped)
            for row in rows:
                ceiling = row['upper_rival']
                ties = 1 if row['spans']==2 else 0
                if row['spans']==2 and label=='U':
                    groups = defaultdict(list)
                    for i in left:
                        groups[masks[i] if grouped else i].append(i)
                    counts = 0
                    scores = []
                    for ids in groups.values():
                        for j in right:
                            scores.append(prices[j]['added_last']+sum(prices[i]['added_last']+h[i,j] for i in ids))
                    # There are also disjoint pairs on the left. Bound
                    # their interaction by the maximum interior ratio.
                    upper = 0
                    for a,b in combinations(groups.values(),2):
                        if masks[a[0]] & masks[b[0]]:
                            continue
                        counts += 1
                        x,y = (sum(prices[i]['added_last'] for i in ids) for ids in (a,b))
                        r,s = (max(Fraction(menu[i]['full'],menu[i]['inside']) for i in ids) for ids in (a,b))
                        upper = max(upper,int(min(x*s+y,y*r+x)))
                    check(upper<goal and max(scores)==goal and counts+len(scores)==row['sets'],
                          'wrong disjoint optimum')
                    ties = scores.count(goal)
                    ceiling = max(upper,max(v for v in scores if v<goal))
                check(ceiling<goal,'unresolved disjoint rival')
                q.append(dict(panel=label,model=row['model'],spans=row['spans'],sets=row['sets'],
                              selected=row['selected'],goal=goal,best_other_bound=row['upper_rival'],
                              ties=ties,best_strict_rival_bound=ceiling))
    return q


def size(common,volumes,required=0):
    return sum(v*prod(n for i,n in enumerate(volumes) if k>>i & 1)
               for k,v in common.items() if k & required==required)


def marked(out,src,steps):
    first = table(src/'K-candidates.tsv')
    fixed = table(out/'K-candidates.tsv')
    after = table(out/'U-candidates.tsv')
    legacy = table(out/'U-legacy.tsv')
    p = [fixed[i] for i in FIRST+OLD]
    q = [after[i] for i in BATCH+ANCHORS]
    r = [first[i] for i in FIRST+OLD]
    s = [legacy[i] for i in BATCH+ANCHORS]
    k0,k = contexts(src/'plan/17253-all.tsv',p)
    u0,u = contexts(out/'first/25818-all.tsv',q)
    check(not any(v&3==3 for v in k) and all(v['full']==w['full'] for v,w in zip(p[:2],r[:2])),
          'changed or co-occurring first interventions')
    check(all(crosses(a['mask'],b['mask']) for a,b in combinations(q[:9],2))
          and all((v&511).bit_count()<=1 for v in u), 'two visits in crossing batch')
    for x,y in ((p,r),(q,s)):
        check(all(a['mask']==b['mask'] and a['inside']==b['inside'] and a['full']>=b['full']
                  for a,b in zip(x,y,strict=True)), 'inconsistent donor identity')

    # The current live volume is on U after the first two changes.
    # D, E and F denote the old priced, old fixed and fresh fixed panels.
    # K marks recover the common fixed mass. U marks cap donor volumes
    # against B30, independently of the direct historical intersections.
    old = [v['inside'] for v in r]
    prior = [v['inside'] for v in r]
    fresh = [v['inside'] for v in p]
    live = [v['inside'] for v in q]
    smaller = [v['inside'] for v in s]
    predicted = []
    for j,step in enumerate(steps):
        if j<2:
            index,counts,values,selected = j,k0,fresh,p[j]
        else:
            index,counts,values,selected = j-2,u0,live,q[j-2]
        check(step['mask']==selected['mask'] and step['before']==size(counts,values)
              and step['active_old']==size(counts,values,1<<index), 'incorrect old joint exposure')
        values[index] = selected['full']
        check(step['after']==size(counts,values) and step['active_new']==size(counts,values,1<<index),
              'incorrect new joint exposure')
        if j<2:
            old[j]=r[j]['full']
        else:
            smaller[index]=s[index]['full']
        if j>=12:
            t=j-10
            old[t]=prior[t]=r[t]['full']
            fresh[t]=p[t]['full']
        predicted.append(dict(common_D=size(k0,prior),common_E=size(k0,old),common_F=size(k0,fresh),
                              common_B30=size(k0,old) if j<2 else size(u0,smaller)))
    check(size(k0,fresh)==size(u0,[v['full' if i>=10 else 'inside'] for i,v in enumerate(q)]),
          'different fixed counts')
    visits,parts = [],[]
    for key,cuts,counts,hist,limit in (('K',p,k0,k,2),('U',q,u0,u,10)):
        delta = split(counts,cuts)
        names = lambda v: ','.join(str(c['state']) for i,c in enumerate(cuts) if v>>i & 1) or '-'
        for v in sorted(hist.keys()|delta.keys()):
            visits.append(dict(panel=key,mask=v,states=names(v),contexts=counts.get(v,0),
                               visits=hist.get(v,0),increment=delta[v]))
        totals = defaultdict(int)
        for v,n in delta.items():
            totals[v & ((1<<limit)-1)] += n
        for v,n in sorted(totals.items()):
            parts.append(dict(panel=key,states=names(v),changes=v.bit_count(),trees=n))
    return predicted,visits,parts


def reopen(out,write=False):
    menu = table(out/'H-candidates.tsv')
    earlier = table(out/'U-candidates.tsv')
    costs = {v['state']:v for v in map(numbers,records(out/'H-costs.tsv'))}
    check(max(costs,key=lambda i:Fraction(costs[i]['added_last'],costs[i]['first']))==21930
          and max(costs,key=lambda i:costs[i]['added_last'])==31491
          and {i for i in costs if menu[i]['image']==62087}==set(ALIASES), 'changed new shortlist')
    check(all(menu[i]['image']==earlier[j]['image'] and menu[i]['mask']==earlier[j]['mask']
              for i,j in zip(OTHER,[j for j in RIGHT if j!=28502],strict=True)), 'lost right image')
    check(all(crosses(menu[i]['mask'],menu[j]['mask']) for i,j in combinations(MORE[:6],2))
          and all(not menu[i]['mask']&menu[j]['mask'] for i in MORE[:6] for j in ALIASES)
          and len({menu[i]['mask'] for i in ALIASES})==1, 'incompatible reopened marks')
    selected = [dict(panel=tag,part='anchor' if i in LAST else 'new',state=i,image=menu[i]['image'])
                for tag,group in [('right',OTHER),('reopened',MORE)] for i in group+LAST]
    path = out/'next/selected.tsv'
    if write:
        emit(path,selected)
        return
    check(records(path)==[{k:str(v) for k,v in x.items()} for x in selected], 'wrong new selection')
    cuts = [menu[i] for i in MORE+LAST]
    counts,hist = contexts(out/'batch/28502-all.tsv',cuts)
    check(all((k&63).bit_count()<=1 and ((k>>6)&15).bit_count()<=1 for k in hist), 'duplicate marked hole')
    start = sum(hist.values())
    fixed = [v['inside'] for v in cuts[:10]]+[v['full'] for v in cuts[10:]]
    base = size(counts,fixed)
    probes = []
    for j,i in enumerate(MORE):
        p = out/'next'/str(i)
        a, = active(p)
        g = one(p/'gate.tsv')
        c,v = costs[i],menu[i]
        changed = fixed.copy()
        changed[j] = v['full']
        check(all(a[k]==v[k] for k in ('state','image','tips','mask')) and a['before']==start
              and a['active_new']==g['trees'] and g['state']==i and g['tips']==v['tips']
              and a['added']==a['active_new']-a['active_old']==g['added']==v['gain']==a['after']-start
              and a['exterior']==c['first'] and size(counts,changed)-base==c['added_last']
              and g['eligible']==int(not g['miss'] and not g['missing']) and 0<=g['miss']<=g['original_exposed'],
              'wrong conditional gate or volume')
        probes.append(dict(image=v['image'],exterior=c['first'],gain=c['added_last'],**g))
    earlier = {v['panel']:int(v['trees']) for v in records(out/'projection.tsv')}
    check(base==earlier['priced'], 'lost base after reopening')
    cases = []
    for r,(tag,k) in zip(records(out/'next/projection.tsv'), [('right',5),('reopened',10)], strict=True):
        q = numbers(r,'panel')
        n = size(counts,[v['full'] for v in cuts[:k]]+fixed[k:])
        gains = sum(v['gain'] for v in probes[:k])
        check(r['panel']==tag and q['trees']==n>=base+gains and q['states']==k+3
              and q['images']==len({v['image'] for v in cuts[:k]+cuts[10:]})
              and q['common_nine']==earlier['nine']<=q['common_fixed']<=min(n,earlier['full'])
              and q['common_previous']==(base if k==5 else earlier['nine'])
              and (k==10 or n==earlier['nine']==base+gains), 'different reopened cardinality')
        union = n+earlier['full']-q['common_fixed']
        cases.append(dict(panel=tag,**q,marginal=gains,interaction=n-base-gains,above_fixed=n-earlier['full'],
                          combined=union,combined_gain=union-base))
    return dict(next=probes,reopened=cases)


def growth(out,src,steps):
    result = menus(out,src)
    result['joint'] = compare(out)
    projected,visits,parts = marked(out,src,steps)
    result.update(visits=visits,increments=parts)
    result.update(prepare(out,True))
    order,alternatives = plan(out/'edges.tsv')
    check([r['state'] for r in order]==list(LAST)
          and (out/'order.txt').read_text()==''.join(f"{r['state']} {r['image']}\n" for r in order)
          and alternatives[0]['total']==sum(r['exterior'] for r in steps[-3:]), 'different anchor order')
    result['order']=alternatives
    rows = records(out/'projection.tsv')
    previous = steps[-1]['after']
    for v,w in zip(rows,result['crossing'],strict=True):
        check(v['panel']==w['panel'] and int(v['trees'])==w['trees'] and int(v['common_previous'])==previous
              and int(v['states'])==3+w['left_states']+w['right_states']
              and int(v['images'])==3+w['left_spans']+w['right_states'], 'projected physical count')
        previous=w['trees']
    result['projection']=rows
    result.update(reopen(out))
    return result,projected


if __name__ == '__main__':
    reopen(Path(argv[1]),True)
