"""Pool the two-site fee by pinned alignment and source. No borrowing."""
from collections import defaultdict,Counter
from pathlib import Path
from random import Random
import sys
from unittest.mock import patch
from a36_leaf import a35_leaf,witnesses,choose,Moves,check,save,CASES,WIDTHS,records,PUB


def run(data,dest,case):
    totals=defaultdict(Counter)
    details=[]
    bases=witnesses(case,data)
    w=bases['founder'].width
    N=2*len(bases['founder'].f.leaves)-5
    with patch.object(a35_leaf,'N',N):
        for label,base in bases.items():
            balance=0
            for j,policy in choose(bases['founder']):
                m=Moves(base,1<<j)
                rng=Random(f'A36/{case}/{label}/{j}')
                order=list(range(N))
                rng.shuffle(order)
                scatter=rng.choice([i for i in order if i!=m.native])
                credit=2*(N-1)
                before=balance
                extra,balance=divmod(balance+credit,w)
                check((j+1)*credit%w==balance and all(min(k,N-1)+extra<N for k in WIDTHS),'bad prefix credit')
                costs=[m.price(i)for i in range(N)]
                oracle=min(costs)
                check(costs[m.native]==base.score,'not the original placement')
                verify={m.native,scatter,costs.index(oracle)}
                keys={}
                for arm,sites in policy.items():
                    keys[arm]=[sum(m.marginal(i,4*(w-k))for _,k,_ in sites)for i in range(N)]
                    check(all(v<=costs[i]-m.reduced for i,v in enumerate(keys[arm])),'lower bound')
                for start,origin in (('native',m.native),('scatter',scatter)):
                    initial=costs[origin]
                    ids=[i for i in order if i!=origin]
                    queues={arm:sorted(ids,key=z.__getitem__)for arm,z in keys.items()}
                    for limit in WIDTHS:
                        prices={}
                        for arm,queue in dict(blind=ids[:limit],pool=ids[:limit+extra],
                                              **{k:v[:limit]for k,v in queues.items()}).items():
                            win=min([origin,*queue],key=costs.__getitem__)
                            verify.add(win)
                            prices[arm]=initial-costs[win]
                        record=dict(case=case,source=label,start=start,tip=j+1,width=w,places=N,
                                    previous=before,deposit=credit,extra=extra,left=balance,limit=limit,
                                    initial=initial,oracle=oracle,**prices)
                        details.append(record)
                        for arm,v in prices.items():
                            q=totals[label,start,limit,arm]
                            q.update(trials=1,grant=2*(w*min(limit,N-1)+credit),
                                     bill=2*(w*(min(limit,N-1)+extra*(arm=='pool'))+credit*(arm in keys)),
                                     extra=extra*(arm=='pool'),gain=v,hits=int(initial-v==oracle),
                                     wins=int(v>prices['pool']),losses=int(v<prices['pool']))
                            check(q['bill']<=q['grant'],'spent future credit')
                for i in sorted(verify):
                    check(m.verify(i)==costs[i],'unverified regraft')
    prior=list(records(PUB/'A36-B36'/f'{case}-minority.tsv'))
    pools=[]
    for (label,start,limit,arm),v in totals.items():
        pools.append(dict(case=case,source=label,start=start,limit=limit,arm=arm,**v))
        if arm=='pool':
            check(v['grant']-v['bill']==2*(credit*v['trials']%w),'lost carry')
        else:
            r,=[z for z in prior if z['source']==label and z['start']==start and z['group']=='all'
                and int(z['limit'])==limit and z['arm']==arm]
            check((v['gain'],v['hits'],v['bill'])==tuple(int(r[k])for k in ('gains','optimal','bill')),
                  'changed placement order')
    dest.mkdir(exist_ok=True,parents=True)
    save(dest/f'{case}-pool-details.tsv',details)
    save(dest/f'{case}-pool.tsv',pools)
    print(case,'starts',len(details)//len(WIDTHS),flush=True)


if __name__=='__main__':
    for case in sys.argv[3:] or CASES:
        run(Path(sys.argv[1]),Path(sys.argv[2]),case)
