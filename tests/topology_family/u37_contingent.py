"""Exact paid NNI decision trees. An answer reveals just one neighbor's price.

Compare a fixed subset, a policy with optional stopping, and the per-row
minimum. A chart always uses the lowest price already purchased. At most
one extra observation is needed by a clairvoyant policy, even when chart
work is not monotone in the cap.
"""
from collections import defaultdict
from functools import cache
from pathlib import Path
import sys
import numpy as np
from campaign import table
from optimal import check
from u30_run import rows
from u35_census import Panel,measure,text

OBJECTIVES=('worst','regret','sum')
FIELDS='worlds terminal clairvoyant fixed adaptive fixed_set first max_reads charged'


def ids(x):
    return () if x=='-' else tuple(map(int,x.split(',')))


def scan(n,price,fees,prefix):
    """Rows are possible worlds. The paid prefix has been collapsed to its minimum."""
    m,d=price.shape
    d-=1
    cap=[price[:,0]]
    keys=[cap[0].astype(np.int64)]
    charge=[fees[np.arange(m),cap[0]]+n*prefix]
    radix=int(price.max())+1
    check(radix**(d+1)<1<<62 and 0<=d<=6,'wide decision key')
    for mask in range(1,1<<d):
        j=mask.bit_length()
        base=mask^(1<<(j-1))
        cap.append(np.minimum(cap[base],price[:,j]))
        keys.append(keys[base]+price[:,j].astype(np.int64)*radix**j)
        charge.append(fees[np.arange(m),cap[-1]]+n*(prefix+mask.bit_count()))
    bills=np.array(charge,dtype=np.int64)
    oracle=bills.min(axis=0)
    check(np.array_equal(oracle,bills[[0]+[1<<j for j in range(d)]].min(axis=0)) and
          np.all(bills>=n*prefix),'bad clairvoyant')
    return bills,oracle,keys


def group(labels):
    order=np.argsort(labels,kind='stable')
    k=labels[order]
    starts=np.r_[0,np.flatnonzero(k[1:]!=k[:-1])+1]
    ends=np.r_[starts[1:],len(k)]
    index=np.empty_like(order)
    index[order]=np.repeat(np.arange(len(starts)),ends-starts)
    return order,starts,ends,index


def dynamic(n,price,fees,prefix=1):
    bills,oracle,keys=scan(n,price,fees,prefix)
    states,m=bills.shape
    d=price.shape[1]-1
    actions=np.empty((states,m,3),dtype=np.int8)
    costs=np.empty((states,m,3),dtype=np.int64)
    for mask in reversed(range(states)):
        order,starts,ends,index=group(keys[mask])
        def reduce(v):
            # Realized bills per row, chosen separately for each objective.
            w=v[order]
            ans=np.maximum.reduceat(w,starts,axis=0)
            ans[:,2]=np.add.reduceat(w[:,2],starts)
            return ans
        own=bills[mask]
        costs[mask]=np.column_stack((own,own-oracle,own))
        actions[mask]=0
        best=reduce(costs[mask])
        for j in range(d):
            if mask>>j&1:continue
            k=mask|(1<<j)
            alternative=reduce(costs[k])
            prefer=alternative<best
            best=np.minimum(best,alternative)
            keep=prefer[index]
            actions[mask][keep]=j+1
            np.copyto(costs[mask],costs[k],where=keep)
    # At zero mask the public entry is the whole available transcript.
    for a,b in zip(starts,ends,strict=True):
        chosen=order[a:b]
        entry=int(keys[0][chosen[0]])
        y=bills[:,chosen]
        lo=oracle[chosen]
        fixed=(y.max(axis=1),(y-lo).max(axis=1),y.sum(axis=1))
        for t,fn in enumerate((max,max,sum)):
            opt=int(fn(costs[0,chosen,t]))
            f=int(fixed[t].argmin())
            upper=int(fixed[t][f])
            perfect=0 if t==1 else int(fn(lo))
            check(int(best[index[chosen[0]],t])==opt and perfect<=opt<=upper,'dominated policy')
            reads=np.zeros(b-a,dtype=np.int64)
            for _ in range(d):
                j=actions[reads,chosen,t]
                reads|=(1<<j)>>1
            check(np.all(actions[reads,chosen,t]==0) and
                np.array_equal(bills[reads,chosen]-(lo if t==1 else 0),costs[0,chosen,t]),
                'unpaid branch or inconsistent terminal')
            first=actions[0,chosen,t]
            check(first.min()==first.max(),'noncausal first observation')
            sizes=np.array([i.bit_count()for i in range(states)])[reads]
            yield entry,t,chosen,(b-a,int(fixed[t][0]),perfect,upper,opt,f,int(first[0]),
                                  int(sizes.max()),int(sizes.sum())),bills


def literal(price,bills,members,t):
    """Another recurrence, enumerating all response cells in reverse order."""
    d=price.shape[1]-1
    oracle={i:min(int(bills[mask,i])for mask in [0,*[1<<j for j in range(d)]])for i in members}
    fn=sum if t==2 else max
    def cost(mask,i):
        return int(bills[mask,i])-(oracle[i] if t==1 else 0)
    @cache
    def visit(mask,rows):
        candidates=[(fn(cost(mask,i) for i in rows),0)]
        for j in reversed(range(d)):
            if mask>>j&1:continue
            partition=defaultdict(list)
            for i in rows:partition[int(price[i,j+1])].append(i)
            val=fn(visit(mask|1<<j,tuple(group))[0]for group in partition.values())
            candidates.append((val,j+1))
        return min(candidates)
    fixed,option=min((fn(cost(mask,i) for i in members),mask)for mask in reversed(range(1<<d)))
    adaptive,act=visit(0,tuple(members))
    return fixed,adaptive,option,act


def preliminary(panel,cols,prices,fees,prior,labels):
    address={tuple(x):j for j,x in enumerate(cols.tolist())}
    groups=defaultdict(list)
    for r in prior:
        key=tuple(r[k]for k in 'probes order test obstruction start_id observed'.split())
        groups[key].append(r)
    for key,source in groups.items():
        seed=int(key[4])
        probes=ids(source[0]['paid'])
        actions=tuple(int(i) for i in panel.fan[seed]if i not in probes)
        members=[address[ids(r['columns'])]for r in source]
        reads=prices[members][:,[seed,*probes]]
        check(all(tuple(row)==ids(key[-1])for row in reads),'changed prefix')
        price=np.column_stack((reads.min(axis=1),prices[members][:,actions]))
        for score,t,chosen,v,bills in dynamic(panel.n,price,fees[members],1+len(probes)):
            check(len(chosen)==len(members) and literal(price,bills,chosen,t)==v[3:7],
                  'incorrect example decision')
            for i,r in enumerate(source):
                check(ids(r['bills'])==tuple(int(bills[mask,i])for mask in [0,*[1<<j for j in range(len(actions))]]),
                      'prior action tariff')
            labels.append((panel.n,cols.shape[1],*key,OBJECTIVES[t],source[0]['limit'],*v))


def run(binary,out):
    ledger=[]
    records=[]
    examples=[]
    anchors=rows(out/'cells-examples.tsv')
    proofs=iter(rows(out/'cells-oracle.tsv'))
    for n in (3,4,5):
        panel=Panel(n)
        for width in range(1,5):
            cols,prices,_=panel.inputs(width)
            _,_,fees,_,digest=measure(binary,n,cols,prices)
            lock=next(proofs)
            check(digest==lock['oracle_sha256'] and prices.size==int(lock['starts']),'different native tariffs')
            fees=fees[:,:,1]
            preliminary(panel,cols,prices,fees,[r for r in anchors if
                        (int(r['n']),int(r['width']))==(n,width)],examples)
            first=set()
            for seed,fan in enumerate(panel.fan):
                price=prices[:,[seed,*fan]]
                for score,t,chosen,v,bills in dynamic(n,price,fees):
                    ledger.append((n,width,seed,score,OBJECTIVES[t],*v))
                    if v[4]>=v[3] or t in first:continue
                    first.add(t)
                    result=literal(price,bills,chosen,t)
                    check(result==v[3:7],'independent policy price')
                    records.append((n,width,seed,score,OBJECTIVES[t],text(fan),*v))
            print(n,width,prices.size,len(ledger),len(records),flush=True)
    check(next(proofs,None)is None,'unused panels')
    table(out/'contingent.tsv','n width seed price goal '+FIELDS,ledger)
    table(out/'contingent-first.tsv','n width seed price goal fan '+FIELDS,records)
    table(out/'contingent-prior.tsv','n width probes order test obstruction seed observed goal limit '+FIELDS,examples)


if __name__=='__main__':
    run(*map(Path,sys.argv[1:]))
