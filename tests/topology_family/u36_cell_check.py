"""Replay each obstruction outside the array census. Remove tips, sites and group members."""
from collections import defaultdict, Counter
from functools import reduce
from itertools import combinations
from operator import and_
from pathlib import Path
import sys
from campaign import table
from optimal import check
from u29_oracle import catalogue
from u29_region import encode, productions
from u30_run import rows
from u31_shrink import local
from u31_windows import Local
from u32_support import support
from u35_census import alignment,text
from u35_examples import clades,raw
from u35_walk import solve


def problem(z):
    n=int(z['n'])
    masks=list(map(int,z['columns'].split(',')))
    return raw(dict(tips=','.join(alignment(n,masks)),ua='A'*len(masks),start=z['seed']))


def decision(build,z,r,full):
    trees=sorted(catalogue(r.size))
    here=trees.index(r.start)
    fan=[i for i,t in enumerate(trees) if len(clades(r.start)-clades(t))==1]
    check(len(fan)==2*(r.size-2),'non-NNI action')
    amount=int(z['probes'])
    if len(fan)<=amount:
        return None
    ids=tuple((fan if z['order']!='last' else fan[::-1])[:amount])
    actions=[here,*(i for i in fan if i not in ids)]
    price=[r.price(t) for t in trees]
    best=min(price)
    winners=[t for t,v in zip(trees,price) if v==best]
    view=tuple(price[i] for i in (here,*ids))
    fees={}
    charges=[]
    for i in actions:
        cap=min(price[i],*view)
        if cap not in fees:
            v,fee,lines,_=solve(build,r,2,cap,100000)
            check(v['price']==best and v['count']==len(winners),'charge trial')
            if full:
                cl,ru=support(lines,str(len(lines)),r.all+1)
                check(ru==Counter((a,b) for t in winners for _,a,b in productions(t)),'rule support')
            fees[cap]=fee
        charges.append(r.size*(amount+1+(i!=here))+fees[cap])
    cost=min(charges)
    limit=cost if z['test'] in ('same','min') else int(z['limit'])
    allowed=sum(1<<j for j,v in enumerate(charges) if v<=limit)
    if full:
        check((str(here),text(view),text(actions),text(charges),str(allowed),str(cost),str(best),str(len(winners)))==
              tuple(z[k] for k in ('start_id','observed','actions','bills','allowed','minimum','optimum','winners')),
              'incorrect action set')
    return view,cost,allowed


def reason(results,kind):
    if any(v is None for v in results):
        return 'no-actions'
    seen,cost,choices=zip(*results,strict=True)
    if len(set(seen))!=1 or (kind=='same' and len(set(cost))!=1):
        return 'visible'
    if not all(choices):
        return 'unaffordable'
    if reduce(and_,choices):
        return 'common'
    if not all(reduce(and_,s) for s in combinations(choices,len(choices)-1)):
        return 'smaller'
    return 'held'


def run(build,out):
    tests=defaultdict(list)
    for r in rows(out/'cells-examples.tsv'):
        tests[tuple(r[k] for k in ('n','width','probes','order','test','obstruction'))].append(r)
    results,edits=[],[]
    first=set()
    for key,panel in tests.items():
        n,w=map(int,key[:2])
        inputs=list(map(problem,panel))
        reports=[decision(build,z,Local(s),True) for s,z in zip(inputs,panel,strict=True)]
        check(reason(reports,key[4])=='held' and len(panel)==int(panel[0]['members']),'invalid group')
        results.append((*key,len(panel),text(v[2] for v in reports)))
        # Retain the numeric deadline when reducing a group. For the
        # minimum-work test recompute all minima afresh on the new input.
        if key[2:] in first:
            continue
        first.add(key[2:])
        for axis,count in (('tip',n),('site',w)):
            if axis=='tip' and n==3 or axis=='site' and w==1:
                continue
            for i in range(count):
                x=tuple(k for k in range(n) if axis!='tip' or k!=i)
                y=tuple(k for k in range(w) if axis!='site' or k!=i)
                answers=[decision(build,z,local(s,x,y),False) for s,z in zip(inputs,panel,strict=True)]
                edits.append((*key,axis,i+1,reason(answers,key[4])))
    head='n width probes order test obstruction '
    table(out/'cells-replay.tsv',head+'members masks',results)
    table(out/'cells-edits.tsv',head+'axis index result',edits)


if __name__=='__main__':
    run(*map(Path,sys.argv[1:]))
