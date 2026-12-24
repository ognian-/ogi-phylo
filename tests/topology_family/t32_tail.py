"""Exploratory second-draw selection. No changes to the registered panel."""
from collections import defaultdict
from itertools import product

from a15_founder import check
from a15_founder_native import read
from t29_live_open import save
from t32_score import COST, CAPS, make_pair, merit, mass, compare

FILES = ('t32-tail.tsv','t32-tail-draws.tsv','tails.tsv')
POLICIES = ('first','releases','neutral','neutral_release','twice','four')


def nominate(readings,method):
    """Select on pre-grant readings, before looking at any physical returns."""
    if method in ('first','twice','four'):
        return list(range(1,{'first':2,'twice':3,'four':5}[method])),0
    signal,cost = ('predicted','test') if method=='releases' else ('neutral','census')
    winner = max(range(1,5),key=lambda j:readings[j][signal])
    secondary = 0
    if method=='neutral_release':
        # Chosen in hindsight after inspecting the sole neutral-only miss.
        top = [j for j in range(1,5) if readings[j]['neutral']==readings[winner]['neutral']]
        if len(top)>1:
            secondary = sum(readings[j]['test'] for j in top)+len(top)-1
            winner = max(top,key=lambda j:readings[j]['predicted'])
    # Charge all hypothetical draws and diagnostics. The selected sample
    # already appears once in its physical path.
    extra = sum(r['draw']+r[cost] for r in readings.values())+3+secondary-readings[winner]['draw']
    return [winner],extra


def run_trial(path,readings,method,cap):
    order,extra = nominate(readings,method)
    limit = CAPS[cap]
    parent = path['repair']
    spent = [int(parent[k]) for k in COST]
    check(all(u<=v for u,v in zip(spent,limit,strict=True)), 'unaffordable repair')
    winner,completed = parent,0
    for j in order:
        move = path[j]
        check(move['parent']==parent['state']==readings[j]['parent'] and
              readings[j]['source']==move['source'], 'wrong tail')
        need = [s+int(move[k])-int(parent[k]) for s,k in zip(spent,COST,strict=True)]
        need[-1] += extra
        if any(u>v for u,v in zip(need,limit,strict=True)):
            break
        if completed==0 or merit(move)>merit(winner):
            winner = move
        spent = need
        completed += 1
    return dict(method=method,cap=cap,first=order[0],attempts=completed,extra=extra if completed else 0,
                winner=winner['state'],version=winner['version'],price=int(winner['price']),
                count=int(winner['count']),room=int(winner['room']),tbr=spent[0],profile=spent[1],
                grammar=spent[2])


def diagnostic(out,dest,screens):
    inputs,paths = defaultdict(dict),defaultdict(list)
    for r in screens:
        inputs[r['trial'],r['offer']][int(r['ordinal'])] = r
    for r in read(out/'t32-states.tsv'):
        paths[r['trial']].append(r)
    results,summary = [],[]
    for v in read(out/'t32-decisions.tsv'):
        if v['cell']=='sentinel':
            continue
        token = v['trial']
        for arm,path in make_pair(paths[token]).items():
            data = inputs[token,arm]
            check(set(data)==set(range(1,5)),'incomplete second draws')
            for cap in ('half','full'):
                rows = [run_trial(path,data,k,cap) for k in POLICIES]
                for r in rows:
                    compare(r,rows[0],'baseline')
                    compare(r,rows[-1],'retry')
                    results.append(dict(trial=token,group=v['group'],lane=v['lane'],offer=arm,
                                        weight=mass(v)/2,**r))
    for cap,method in product(('half','full'),POLICIES):
        rows = [r for r in results if r['cap']==cap and r['method']==method]
        check(len(rows)==152 and sum(r['weight'] for r in rows)==1,'wrong mixture')
        record = dict(cap=cap,method=method,anchors=len(rows),
                      changed=sum(r['first']!=1 for r in rows),
                      stopped=sum(r['attempts']==0 for r in rows))
        for k in ('price','room','tbr','profile','grammar','extra','attempts'):
            record[k] = sum(r[k] for r in rows)
            record['expected_'+k] = sum(r[k]*r['weight'] for r in rows)
        for ref in ('baseline','retry'):
            outcomes = [r[ref+'_result'] for r in rows]
            record[ref+'_wtl'] = '/'.join(str(outcomes.count(x)) for x in (1,0,-1))
            for sign,name in ((1,'wins'),(-1,'losses')):
                record[ref+'_score_'+name] = sum(sign*r[ref+'_score']>0 for r in rows)
            record[ref+'_gain'] = sum(r['weight']*r[ref+'_score'] for r in rows)
        summary.append(record)
    save(dest/FILES[0],summary)
    save(dest/FILES[1],screens)
    save(dest/FILES[2],results)
