"""First-action intersections in common coordinates, including more than pairs."""
from collections import Counter
from functools import cache
from itertools import combinations
from pathlib import Path
import sys
import numpy as np
from campaign import table
from optimal import check
from u29_region import encode
from u35_census import Panel,measure,text


@cache
def group(masks):
    # At most seven possible actions. Inclusion minimal obstructions
    # never need more witnesses than available actions.
    empty=pair=triple=None
    for i,a in enumerate(masks):
        for j in range(i):
            b=masks[j]
            if not (a&b):
                if pair is None:
                    pair=(j,i)
            else:
                for k in range(j):
                    c=masks[k]
                    if c&a and c&b and not (a&b&c):
                        triple=(k,j,i)
                        break
            if pair and triple:
                break
        if pair and triple:
            break
    if not pair and not triple:
        # Exact set-cover dynamic program on intersections.
        front={(1<<7)-1:()}
        for i,m in enumerate(masks):
            for state,prior in list(front.items()):
                z=state&m
                candidate=(*prior,i)
                if z not in front or len(front[z])>len(candidate):
                    front[z]=candidate
        empty=front.get(0)
    return pair,triple,empty


def bitset(v):
    return sum(1<<int(i) for i in v)


def separator(panel,seed,probes,chosen,prices,fees,allowed,limit):
    # Literal minimum number of additional reads, charged even if the
    # separating path dominates a former minimum or misses its deadline.
    actions=[int(i) for i in panel.fan[seed] if i not in probes]
    def enough(q):
        classes={}
        for i in chosen:
            key=tuple(prices[i,k] for k in q)
            classes[key]=classes.get(key,int(allowed[i]))&int(allowed[i])
        return all(classes.values())
    best=None
    for k in range(1,len(actions)+1):
        for x in combinations(actions,k):
            if enough(x):
                best=x
                break
        if best:
            break
    if best is None:
        return '-',-1,-1,-1
    success=0
    best_charge=0
    for i in chosen:
        paid=(seed,*probes,*best)
        entry=min(prices[i,k] for k in paid)
        options=[int(fees[i,entry,1])]
        for j in actions:
            if j not in best:
                options.append(panel.n+int(fees[i,min(entry,prices[i,j]),1]))
        billed=panel.n*len(paid)+min(options)
        success+=billed<=limit
        best_charge=max(best_charge,billed)
    return text(best),panel.n*len(best),best_charge,success


def run(binary,out):
    summaries,examples,pins=[],[],[]
    for n in (3,4,5):
        panel=Panel(n)
        d=panel.fan.shape[1]
        q=n<<(n-1)
        for width in range(1,5):
            cols,prices,_=panel.inputs(width)
            best,volume,fees,strict,digest=measure(binary,n,cols,prices)
            pins.append((n,width,len(cols),prices.size,digest))
            indices=np.arange(len(prices))[:,None]
            for k,ordering in ((0,'none'),(1,'first'),(1,'last'),(2,'first'),(2,'last')):
                if k>=d:
                    continue
                tally={kind:Counter() for kind in ('min','same','2Q','3Q')}
                example={}
                for seed,fan in enumerate(panel.fan):
                    probes=tuple(map(int,(fan if ordering!='last' else fan[::-1])[:k]))
                    actions=(seed,*(int(i) for i in fan if i not in probes))
                    transcript=prices[:,(seed,*probes)]
                    entry=transcript.min(axis=1)
                    caps=np.minimum(prices[:,actions],entry[:,None])
                    spent=fees[indices,caps,1]+n*(k+1)
                    spent[:,1:]+=n
                    minimum=spent.min(axis=1)
                    radix=int(prices.max())+1
                    transcript_id=transcript.astype(np.int64)@(radix**np.arange(k+1))
                    powers=1<<np.arange(len(actions))
                    for kind,total in tally.items():
                        limit=minimum if kind in ('min','same') else int(kind[0])*q
                        targets=(spent<=np.reshape(limit,(-1,1)))@powers
                        possible=np.flatnonzero(targets)
                        total['possible']+=len(possible)
                        if not len(possible):
                            continue
                        group_id=transcript_id
                        if kind=='same':
                            group_id=transcript_id*(int(minimum.max())+1)+minimum
                        # Find the empty intersections. Retain one row per
                        # distinct allowed action set in each conflicting cell.
                        ordered=possible[np.argsort(group_id[possible],kind='stable')]
                        ids=group_id[ordered]
                        starts=np.r_[0,np.flatnonzero(ids[1:]!=ids[:-1])+1]
                        ends=np.r_[starts[1:],len(ordered)]
                        total['cells']+=len(starts)
                        common=np.bitwise_and.reduceat(targets[ordered],starts)
                        for j in np.flatnonzero(common==0):
                            members=ordered[starts[j]:ends[j]]
                            total['blocked']+=1
                            total['affected']+=len(members)
                            unique,index=np.unique(targets[members],return_index=True)
                            masks=tuple(map(int,unique))
                            pair,triple,large=group(masks)
                            check(pair or triple or large,'lost intersection')
                            total['pair']+=bool(pair)
                            total['triple']+=bool(triple)
                            total['only_larger']+=not pair
                            total['min_size']+=2 if pair else 3 if triple else len(large)
                            for key,selection in (('pair',pair),('triple',triple),
                                                  ('higher',None if pair else (triple or large))):
                                if not selection or (kind,key) in example:
                                    continue
                                chosen=tuple(int(members[index[i]]) for i in selection)
                                cert=[int(targets[i]) for i in chosen]
                                check(len(cert)>=2 and not np.bitwise_and.reduce(cert) and
                                      all(np.bitwise_and.reduce(cert[:i]+cert[i+1:]) for i in range(len(cert))),
                                      'nonminimal witness group')
                                ceiling=max(int(minimum[i]) for i in chosen) if kind in ('same','min') else limit
                                test=separator(panel,seed,probes,chosen,prices,fees,targets,ceiling)
                                example[kind,key]=chosen
                                for i in chosen:
                                    bill=spent[i]
                                    z=(bill==minimum[i]) if kind in ('same','min') else bill<=ceiling
                                    check(bitset(np.flatnonzero(z))==targets[i],'mask encoding')
                                    examples.append((n,width,k,ordering,kind,key,len(chosen),seed,
                                        encode(panel.full[seed]),text(probes) if probes else '-',
                                        text(transcript[i]),text(cols[i]),int(best[i]),int(volume[i]),
                                        text(actions),text(bill),int(targets[i]),int(minimum[i]),ceiling,*test))
                for kind,total in tally.items():
                    summaries.append((n,width,k,ordering,kind,prices.size,
                         *(total[x] for x in 'possible cells blocked affected pair triple only_larger min_size'.split())))
            print('input',n,width,len(cols),'example rows',len(examples),flush=True)
    table(out/'cells.tsv','n width probes order test starts possible cells blocked affected pair triple '
          'no_pair size_sum',summaries)
    table(out/'cells-examples.tsv','n width probes order test obstruction members start_id seed paid '
          'observed columns optimum winners actions bills allowed minimum limit separator separator_work '
          'after_max finishable',examples)
    table(out/'cells-oracle.tsv','n width alignments starts oracle_sha256',pins)


if __name__=='__main__':
    run(*map(Path,sys.argv[1:]))
