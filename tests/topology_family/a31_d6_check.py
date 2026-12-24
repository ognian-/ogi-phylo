"""Verify the A31 witness accounting from the outside inward."""
from collections import Counter
from itertools import product
from subprocess import run

from a26_marked import check, key, read
from a28_d6 import MENUS
from a30_d6 import details as previous
from a31_d6 import (ACTIONS, STAGES, SWEEP, collect, contexts, designs, details, diagnostics, emit,
                    index_files, profiles, substitutions)


def check_sums(p,groups,out):
    labels=STAGES
    last=previous(p.a30)
    # Reconstruct regional sums and the sequential incumbent directly
    # from named witness prices in their original rank and excess order.
    old={(key(r),int(r['extra'])):r for r in read(p.a30,'d6-receipts.tsv')}
    totals=Counter()
    changed=Counter()
    paths=Counter()
    num=Counter()
    summary=Counter()
    by_band=Counter()
    for ref,rank,x,y,e,v in details(out):
        num[ref]+=1
        check(rank==num[ref],'reordered result')
        a,b,left,right,extra,row=next(last)
        check((a,b,left,right,extra)==(ref,rank,x,y,e),"different A30 identity")
        check((x,y,e)==groups[ref][rank-1][1:4] and v[0]==row[-1],'changed witness identity')
        values=dict(zip(labels,v,strict=True))
        b='priced' if rank<=10000 else 'next' if rank<=20000 else 'rest'
        for name,value in values.items():
            totals[ref,e,name]+=value
            by_band[ref,e,b,name]+=value
        incumbent=v[0]
        for j,(_,field,_) in enumerate(ACTIONS):
            trial=values[field]
            if trial<incumbent:
                changed[j]+=1
                incumbent=trial
            paths[ref,e,j]+=incumbent
        check(incumbent==v[-1],'incomplete action path')
        stats=(1,v[1]<v[0],v[2]<v[0],v[4]<v[1],v[5]<v[2],v[7]<v[6],v[8]<v[7],
               v[9]<v[8],v[10]<v[9],v[10]<v[0],not v[10])
        for j,value in enumerate(stats):summary[ref,b,j]+=value
    check(next(last,None) is None,"unused A30 row")
    check(num=={r:len(group) for r,group in groups.items()},'incomplete row census')
    sweep=read(out,'d6-sweep.tsv')
    check(len(sweep)==9 and {(key(r),r['ranks']) for r in sweep}==
          set(product(MENUS,('priced','next','rest'))),'different bands')
    for r in sweep:
        check(list(map(int,list(r.values())[3:]))==[summary[key(r),r['ranks'],i] for i in range(len(SWEEP.split()))],
              'wrong band total')
    known=set()
    expected=Counter()
    contributions=Counter()
    ranks=('priced','next','rest')
    for r in read(out,'d6-receipts.tsv'):
        ref=key(r)
        k,e=int(r['k']),int(r['extra'])
        prior=old[ref,e]
        check((ref,e) not in known and r['k']==prior['k'] and r['previous']==prior['joint']
              and r['untouched']==prior['untouched'],'different regional record')
        known.add((ref,e))
        unpriced=int(r['untouched'])
        for field in labels:
            check(unpriced+totals[ref,e,field]==int(r[field]),'different regional sum')
        for alias in p.aliases[ref]:
            i=k+e-p.meta[alias]
            if 0<=i<len(p.copies[alias]):
                weight=p.ways[alias]*p.copies[alias][i]
                for field in labels:
                    expected[alias,field]+=weight*int(r[field])
                    for band in ranks:
                        contributions[ref,band,field]+=weight*by_band[ref,e,band,field]
                for j in range(len(ACTIONS)):
                    expected[alias,j]+=weight*(unpriced+paths[ref,e,j])
    check(known==old.keys(),'uncovered region')
    for r,(ref,band) in zip(read(out,'d6-bands.tsv'),product(MENUS,ranks),strict=True):
        check((key(r),r['ranks'])==(ref,band) and
              all(int(r[f])==contributions[ref,band,f] for f in labels),'wrong band weights')
    baseline={key(r):int(r['joint']) for r in read(p.a30,'d6-ledgers.tsv')}
    ledger=read(out,'d6-ledgers.tsv')
    check(set(map(key,ledger))==baseline.keys() and len(ledger)==len(baseline),'missing alias')
    aggregate=Counter()
    progress=Counter()
    classes=Counter()
    for r in ledger:
        a=key(r)
        prev=baseline[a]
        def amount(field):
            return min(prev,expected[a,field]) if p.refs[a] in MENUS else prev
        for field in labels:
            n=amount(field)
            aggregate[field]+=n
            check(int(r[field])==n,'wrong class weight or cap')
        aggregate['classes']+=1
        aggregate['improved']+=int(r['joint'])<prev
        aggregate['zero']+=int(r['joint'])==0
        current=prev
        for j in range(len(ACTIONS)):
            v=amount(j)
            classes[j]+=v<current
            progress[j]+=v
            current=v
    final,=read(out,'d6-final.tsv')
    check(dict(aggregate)=={k:int(v) for k,v in final.items()},'global d6 mismatch')
    cost={r['profile']:int(r['products']) for r in read(out,'d6-profiles.tsv')}
    end=aggregate['previous']
    for j,(r,(name,field,algo)) in enumerate(zip(read(out,'d6-actions.tsv'),ACTIONS,strict=True)):
        start,end=end,progress[j]
        wanted=[name,algo,cost.get(algo,0),sum(num.values()),changed[j],classes[j],start,end,start-end]
        check(list(r.values())==list(map(str,wanted)),'different work trajectory')
    check(end==aggregate['joint'],'last action not final')
    print('d6 ledger and action totals independently verified',flush=True)


def pair_oracle():
    """Unpacked two-character star recurrence with Python integers."""
    from functools import lru_cache
    from math import comb

    def combine(a,b):
        both=a&b&3
        return 4*(a//4+b//4+(not both))+(both or (a|b)&3)

    @lru_cache(maxsize=None)
    def star(items):
        if len(items)==1:return ((*items[0],1),)
        runs=Counter(items[1:])
        result=Counter()
        for selected in product(*(range(n+1) for n in runs.values())):
            a,b=[items[0]],[]
            copies=1
            for (pair,n),k in zip(runs.items(),selected,strict=True):
                a.extend([pair]*k)
                b.extend([pair]*(n-k))
                copies*=comb(n,k)
            if not b:continue
            for x,y,n in star(tuple(a)):
                for w,z,m in star(tuple(b)):
                    result[combine(x,w),combine(y,z)]+=copies*n*m
        return tuple((*key_,n) for key_,n in result.items())

    def estimate(nodes,q,r):
        histograms=[]
        for _,tips,children in nodes:
            counts=Counter()
            for group in product(*(histograms[i] for i in children)):
                extraA=extraB=0
                n=1
                colors=[(q[i],r[i]) for i in tips]
                for x,y,ways in group:
                    extraA+=x//4
                    extraB+=y//4
                    n*=ways
                    colors.append((x&3,y&3))
                for a,b,w in star(tuple(sorted(colors))):
                    counts[a+4*extraA,b+4*extraB]+=w*n
            histograms.append([(*k,n) for k,n in counts.items()])
        return counts
    return estimate


def audit_projection(build,infos,queries):
    """Price each new column without A31's joint recurrence."""
    from a26_marked_prices import curve, hierarchy
    pair=pair_oracle()
    with (build/'singles').open() as stream:
        for j,(ids,menus) in enumerate(queries):
            profiles=[]
            for _ in menus:
                cells=[]
                for site in (960,1815):
                    n,*data=map(int,stream.readline().split())
                    check(len(data)==2*n,'incorrect marginal length')
                    cells.append(dict(zip(data[::2],data[1::2],strict=True)))
                n,*data=map(int,stream.readline().split())
                check(len(data)==3*n,'wrong new pair dimensions')
                cells.append({(a,b):c for a,b,c in zip(data[::3],data[1::3],data[2::3],strict=True)})
                profiles.append(cells)
            seen=set()
            for (ref,w),index in ids.items():
                _,_,positions,_,q,_,factors=infos[ref]
                nodes,volume=hierarchy(factors[j],w)
                if index not in seen:
                    expected=pair(nodes,q[positions.index(960)],q[positions.index(1815)])
                    check(expected==profiles[index][-1],'wrong new pair count')
                    seen.add(index)
                for k,site in enumerate((960,1815)):
                    known=curve(nodes,q[positions.index(site)])
                    observed=profiles[index][k]
                    check(sum(observed.values())==volume and observed==
                          {4*cost+mask:n for mask,cost,n in known},'different one-site projection')
        check(not stream.read(),'unexpected singleton response')
    print('d6 all 960/1815 pairs, singleton marginals and hierarchy volumes verified',flush=True)


def reverse(build,out,queries):
    # Reverse all siblings on a deterministic prefix of the two expensive
    # profiles, and on every two-site hierarchy. The complete files are
    # checked by projection and the row-by-row replay.
    for name,design,limit in profiles(queries):
        n={'right':1200,'duo':limit,'left':1}[name]
        engine=build/('right' if name=='right' else 'left')
        with (build/'reverse.in').open('w') as stream:emit(stream,design,name,n,True)
        with (build/'reverse.in').open('rb') as src,(build/'reverse.out').open('wb') as dst:
            with (build/'reverse.log').open('wb') as log:
                run([engine],stdin=src,stdout=dst,stderr=log,check=True)
        with (out/f'd6-{name}.txt').open('rb') as known,(build/'reverse.out').open('rb') as new:
            for j in range(n):
                observed=new.readline()
                check(observed and observed==known.readline(),'different reversed response')
            check(not new.read(),'unexpected reversed line')
        print('d6 reversed',name,n,flush=True)


def audit(p,infos,groups,out,build,deep):
    check_sums(p,groups,out)
    if not deep:return
    vol,prices=collect(p,groups)
    queries=designs(infos,groups,vol)
    reverse(build,out,queries)
    index_files(build,p,infos,groups,queries)
    contexts(p,infos,groups,prices,queries,build,True)
    for name in ('d6-pressure.tsv','d6-conflicts.tsv'):
        check((build/name).read_bytes()==(out/name).read_bytes(),'different site screen')
    substitutions(p,build,out,True)
    audit_projection(build,infos,queries)
    diagnostics(p,infos,build,out,build)
    for name in ('d6-coverage.tsv','d6-obstructions.tsv','d6-next.tsv'):
        check((build/name).read_bytes()==(out/name).read_bytes(),'different d6 diagnostics')
