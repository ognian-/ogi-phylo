"""Replay a finite quote book, disclosing one price at a time.

Retiring any mass in the current feasible packing touched by a new row
leaves a feasible lower certificate for the *updated LP*. This bounds
the largest possible reduction before reading that quote. The bound is
on this price relaxation, never a lower count on a tree population.
"""
from collections import defaultdict
from functools import cache
from pathlib import Path
import sys
from optimal import check
from a38_cover import simplex
from a38_counter import vertices,incidence,rows
from t29_live_open import save

AREA=vertices(True)


@cache
def cases(key):
    return tuple(i for i,v in enumerate(AREA)if incidence(v,key))


@cache
def mask(key):
    return tuple(int(i in cases(key))for i in range(len(AREA)))


def solve(paid):
    keys=sorted(paid)
    value,x,w,pivots=simplex([mask(k)for k in keys],[paid[k]for k in keys])
    check(all(sum(x[i]for i in cases(k))<=paid[k]for k in keys),'overspent mass')
    check(all(sum(t for k,t in zip(keys,w,strict=True)if i in cases(k))>=1
              for i in range(len(AREA))),'uncovered sign vector')
    return value,x,pivots


def measure(root):
    def load(name):return rows(root/f'd10-{name}.tsv')
    def key(r,path='path'):return r['rank'],r['group'],r[path]
    before={r['rank']:int(r['signed'])for r in load('targets')}
    gold=sum(int(r['bands'])for r in load('targets'))
    caps={key(r,'route'):int(r['best'])for r in load('refined')}
    inner={key(r,'route')for r in load('actions')}
    groups=defaultdict(list)
    for r in load('groups'):groups[r['rank']].append(r['group'])
    def bill(n,upper,override=None,trial=0):
        def read(j,h):
            t=n,j,h
            if t==override:return trial
            if t in inner:return min(caps[t],read(j,h+'0')+read(j,h+'1'))
            check(h=='r' or t in caps,'incomplete signed tree')
            return upper.get(t,caps.get(t,0))
        return min(before[n],sum(read(j,'r')for j in groups[n]))
    book=defaultdict(dict)
    for r in load('threshold-prices'):
        t=key(r)
        check(t not in inner and t in caps,'ineligible address')
        book[t][r['name']+'.'+r['piece']]=int(r['upper'])
    leaves=list(book)
    choices=sorted(book[leaves[0]])
    check(len(leaves)==12 and len(choices)==34 and all(sorted(p)==choices for p in book.values()),
          'changed offer set')
    grid=[k for k in choices if k.startswith('g012.')]
    old=[k for k in choices if '2'not in k.split('.')[0]]
    check(len(grid)==8 and len(old)==10,'wrong cold menu')
    output,trace=[],[]
    def observe(method,seed,mode):
        paid={t:dict(root=caps[t])for t in leaves}
        upper,plans,sum_mass,retained={},{},{},{}
        opened=pivots=prices=considered=options=0
        def settle(t):
            nonlocal pivots,opened,considered
            cost,x,k=solve(paid[t])
            pivots+=k
            opened+=1
            upper[t]=int(cost)
            sum_mass[t]=cost
            # Scores of all unpaid rows depend only on this packing.
            left=[k for k in choices if k not in paid[t]]
            # Keep the part of this primal that remains feasible even
            # if *all* missing prices are zero. Apply the same ancestor
            # caps to these lower estimates of the full LP.
            affected={i for k in left for i in cases(k)}
            retained[t]=int(sum(v for i,v in enumerate(x) if i not in affected))
            if mode=='mass' and left:
                considered+=len(left)
                plans[t]=min((-sum(x[i]for i in cases(k)),k)for k in left)
            else:
                plans.pop(t,None)
        for t in leaves:
            for k in seed:
                paid[t][k]=book[t][k]
                prices+=1
            settle(t)
        prior=sum(before.values())
        current={n:bill(n,upper)for n in before}
        def log():
            after=sum(current.values())
            low=sum(floor.values())
            check(low<=gold<=after<=prior,'unsound replay')
            output.append(dict(method=method,prices=prices,programs=opened,pivots=pivots,
                        candidates=considered,options=options,initial=prior,after=after,
                        saved=prior-after,missed=after-gold,at_most=after-low))
        floor={n:bill(n,retained)for n in before}
        open_gap=sum(floor.values())<sum(current.values())
        log()
        if mode=='fixed':
            # Round-robin, lexicographic within the order of the acquired leaves.
            queue=iter((t,k)for k in choices if k not in seed for t in leaves)
        while prices<408:
            if mode=='fixed':
                t,k=next(queue)
                ceiling=-1
            else:
                def opportunity(t):
                    negative,k=plans[t]
                    trial=int(sum_mass[t]+negative)
                    return (bill(t[0],upper,t,trial)-current[t[0]],negative,t,k)
                options+=len(plans)
                neg,_,t,k=min(map(opportunity,plans))
                ceiling=-neg
            check(k not in paid[t],'repeated purchase')
            paid[t][k]=book[t][k]
            prices+=1
            settle(t)
            n=t[0]
            cut=current[n]-bill(n,upper)
            check(cut>=0 and (ceiling<0 or cut<=ceiling),'exceeded opportunity')
            current[n]-=cut
            floor[n]=bill(n,retained)
            still_open=sum(floor.values())<sum(current.values())
            if mode=='mass':
                trace.append(dict(method=method,order=prices,rank=n,group=t[1],path=t[2],quote=k,
                                  positive=int(ceiling>0),improves=int(cut>0)))
            if prices in (120,160,192,240,312,408) or (open_gap and not still_open):log()
            open_gap=still_open
        check(sum(current.values())==gold,'missed full book')
    observe('fixed',grid,'fixed')
    observe('cube-first',grid,'mass')
    observe('old-first',old,'mass')
    dual=[r for r in load('threshold-dual')if r['method']=='mixed']
    postage=sum(len(r['weight'].split(','))-int('root='in r['weight']) for r in dual)
    check(all(r['weight']!='-'for r in dual),'empty dual')
    # The full-book certificates are a hindsight comparator only.
    output.append(dict(method='hindsight',prices=postage,programs=0,pivots=0,candidates=0,
        options=0,initial=sum(before.values()),after=gold,saved=sum(before.values())-gold,
        missed=0,at_most='-'))
    return {'portfolio':output,'purchases':trace}


if __name__=='__main__':
    root=Path(sys.argv[1])
    for name,value in measure(root).items():
        target=root/f'd10-{name}.tsv'
        if '--check'in sys.argv:
            check(rows(target)==[{k:str(v)for k,v in q.items()}for q in value],'changed purchases')
        else:
            save(target,value)
