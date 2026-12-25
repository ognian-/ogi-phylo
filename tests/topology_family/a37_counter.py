"""Reprice alternatives on the identical signed forest, without rerunning the selector."""
from collections import Counter,defaultdict
from pathlib import Path
import sys
from optimal import check
from c36_tables import rows
from t29_live_open import save


def replay(root):
    def records(name):
        return rows(root/('d10-'+name+'.tsv'))
    base={}
    kids=set()
    for r in records('refined'):
        a=r['rank'],r['group'],r['route']
        check(a not in base,'duplicate signed node')
        base[a]=int(r['best'])
    for r in records('actions'):
        a=r['rank'],r['group'],r['route']
        check(a not in kids and base[a]==int(r['prior']),'signed parent mismatch')
        kids.add(a)
        for i,k in enumerate(('first','second')):
            check(base[a[0],a[1],a[2]+str(i)]==int(r[k]),'wrong branch')
    panels=defaultdict(list)
    for r in records('groups'):
        n,j=r['rank'],r['group']
        check(base.get((n,j,'r'),0)==int(r['root']) and j not in panels[n],'wrong signed groups')
        panels[n].append(j)
    prices=iter(records('threshold-prices'))
    methods=('axis0','axis1','axes','grid','sum','slack','grid_sum','all')
    offers=defaultdict(dict)
    cost=Counter()
    for r in records('thresholds'):
        a=r['rank'],r['group'],r['path']
        n=a[0]
        check(a not in kids and base[a]==int(r['initial']),'not a signed leaf')
        t=r['method']
        q=offers[a]
        ids=[]
        for j in range(int(r['pieces'])):
            v=next(prices)
            check(all(r[k]==v[k]for k in 'rank group path sites cuts method'.split())
                  and int(v['piece'])==j+1,'unpaid threshold')
            price=min(base[a],int(v['moment']),base[a] if v['tail']=='-' else int(v['tail']))
            check(price==int(v['upper']),'bad partition cap')
            ids.append(price)
        value=min(sum(ids),base[a])
        if t in ('axis0','axis1'):
            q[t+'-cells']=ids
        if t=='grid':
            for key,parts in [('axis0',[(0,1),(2,3)]),('axis1',[(0,2),(1,3)])]:
                value=min(value,sum(min(q[key+'-cells'][k],sum(ids[i]for i in pair))
                                    for k,pair in enumerate(parts)))
        check(value==int(r['separated']),'wrong conditional sum')
        for label in methods:
            if t==label or label=='all' or (label in ('axes','grid','grid_sum')and t.startswith('axis')) \
                    or (label=='grid_sum'and t in ('grid','sum')):
                q[label]=min(q.get(label,base[a]),value)
                cost[n,label]+=len(ids)
        check(q['all']==int(r['best']),'wrong best price')
    check(next(prices,None)is None,'unreported price')
    def aggregate(n,label):
        def walk(j,h):
            k=n,j,h
            if k not in base:
                check(h=='r','missing signed branch')
                return 0
            if k in kids:
                return min(base[k],walk(j,h+'0')+walk(j,h+'1'))
            return offers.get(k,{}).get(label,base[k])
        return sum(walk(j,'r')for j in panels[n])
    result=[]
    for r in records('targets'):
        n=r['rank']
        before=int(r['signed'])
        check(min(int(r['prior']),aggregate(n,None))==before,'wrong signed balance')
        for name in methods:
            new=min(before,aggregate(n,name))
            check(int(r['bands'])<=new<=before and(name!='all'or new==int(r['bands'])),'wrong parent')
            result.append(dict(rank=n,method=name,prices=cost[n,name],initial=before,after=new,
                               saved=before-new,missed=new-int(r['bands'])))
    return result


if __name__=='__main__':
    root=Path(sys.argv[1])
    target=root/'d10-counterfactual.tsv'
    result=replay(root)
    if '--check'in sys.argv:
        check(rows(target)==[{k:str(v)for k,v in q.items()}for q in result],'changed alternatives')
    else:
        save(target,result)
